#include "DesktopChangeWatcher.h"

#include <QDir>
#include <QMetaObject>
#include <QStandardPaths>

#include <shlobj.h>

namespace deskmoor {

DesktopChangeWatcher* DesktopChangeWatcher::s_instance = nullptr;

DWORD DesktopChangeWatcher::findDesktopExplorerPid() {
    HWND progman = FindWindowW(L"Progman", nullptr);
    HWND defView = progman ? FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr) : nullptr;
    if (!defView) {
        struct SearchCtx {
            HWND defView = nullptr;
        } ctx;
        EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
            auto* c = reinterpret_cast<SearchCtx*>(lp);
            HWND dv = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
            if (dv) {
                c->defView = dv;
                return FALSE;
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&ctx));
        defView = ctx.defView;
    }
    if (!defView) {
        return 0;
    }
    HWND lv = FindWindowExW(defView, nullptr, L"SysListView32", L"FolderView");
    HWND target = lv ? lv : defView;
    DWORD pid = 0;
    GetWindowThreadProcessId(target, &pid);
    return pid;
}

DesktopChangeWatcher::DesktopChangeWatcher(int debounceSec, bool installHook, QObject* parent)
    : QObject(parent)
    , m_debounceSec(qBound(2, debounceSec, 30))
    , m_installHookEnabled(installHook) {
    m_clock.start();
    m_debounceTimer.setSingleShot(true);
    connect(&m_debounceTimer, &QTimer::timeout, this, &DesktopChangeWatcher::onDebounceTimeout);

    const QString userDesktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (!userDesktop.isEmpty() && QDir(userDesktop).exists()) {
        m_fsWatcher.addPath(userDesktop);
    }

    PWSTR pubDesktop = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_PublicDesktop, 0, nullptr, &pubDesktop)) && pubDesktop) {
        const QString pubPath = QString::fromWCharArray(pubDesktop);
        CoTaskMemFree(pubDesktop);
        if (!pubPath.isEmpty() && QDir(pubPath).exists()) {
            m_fsWatcher.addPath(pubPath);
        }
    }

    connect(&m_fsWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString&) {
        triggerObservation();
    });

    if (m_installHookEnabled) {
        s_instance = this;
        rebindHook();
    }
}

DesktopChangeWatcher::~DesktopChangeWatcher() {
    if (m_winEventHook) {
        UnhookWinEvent(m_winEventHook);
        m_winEventHook = nullptr;
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void DesktopChangeWatcher::rebindHook() {
    if (!m_installHookEnabled) {
        return;
    }
    const DWORD pid = findDesktopExplorerPid();
    if (pid == 0) {
        return;
    }
    if (m_winEventHook && m_hookedPid == pid) {
        return;
    }
    if (m_winEventHook) {
        UnhookWinEvent(m_winEventHook);
        m_winEventHook = nullptr;
        m_hookedPid = 0;
    }
    m_winEventHook = SetWinEventHook(
        EVENT_SYSTEM_CAPTUREEND,
        EVENT_SYSTEM_DRAGDROPEND,
        nullptr,
        &DesktopChangeWatcher::winEventProc,
        pid,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    if (m_winEventHook) {
        m_hookedPid = pid;
    }
}

void DesktopChangeWatcher::setDebounceSec(int debounceSec) {
    m_debounceSec = qBound(2, debounceSec, 30);
}

void DesktopChangeWatcher::pauseForGuard(int guardMs) {
    if (guardMs <= 0) {
        return;
    }
    const qint64 until = m_clock.elapsed() + guardMs;
    if (until > m_guardUntilMs) {
        m_guardUntilMs = until;
    }
    m_debounceTimer.stop();
}

bool DesktopChangeWatcher::isGuarded() const {
    return m_clock.elapsed() < m_guardUntilMs;
}

void DesktopChangeWatcher::triggerObservation() {
    if (isGuarded()) {
        return;
    }
    m_debounceTimer.start(m_debounceSec * 1000);
}

void DesktopChangeWatcher::onDebounceTimeout() {
    if (isGuarded()) {
        return;
    }
    emit desktopChangeSettled();
}

bool DesktopChangeWatcher::isDesktopListViewWindow(HWND hwnd) {
    if (!hwnd) {
        return false;
    }
    wchar_t cls[64]{};
    if (GetClassNameW(hwnd, cls, 64) <= 0 || wcscmp(cls, L"SysListView32") != 0) {
        return false;
    }
    HWND parent = GetParent(hwnd);
    if (!parent) {
        return false;
    }
    wchar_t parentCls[64]{};
    return GetClassNameW(parent, parentCls, 64) > 0 && wcscmp(parentCls, L"SHELLDLL_DefView") == 0;
}

void CALLBACK DesktopChangeWatcher::winEventProc(HWINEVENTHOOK,
                                                 DWORD event,
                                                 HWND hwnd,
                                                 LONG idObject,
                                                 LONG,
                                                 DWORD,
                                                 DWORD) {
    if (!s_instance || idObject != OBJID_WINDOW) {
        return;
    }
    if (event != EVENT_SYSTEM_CAPTUREEND && event != EVENT_SYSTEM_DRAGDROPEND) {
        return;
    }
    if (!isDesktopListViewWindow(hwnd)) {
        return;
    }
    QMetaObject::invokeMethod(s_instance, &DesktopChangeWatcher::triggerObservation, Qt::QueuedConnection);
}

}  // namespace deskmoor
