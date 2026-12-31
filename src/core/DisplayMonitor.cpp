#include "DisplayMonitor.h"

#include <windows.h>
#include <shellscalingapi.h>

#include <QGuiApplication>
#include <QScreen>

#include <algorithm>

namespace desklock {

namespace {

constexpr wchar_t kBroadcastWndClass[] = L"DeskLock_DisplayBroadcast_TopWindow";

BOOL CALLBACK enumMonitorsProc(HMONITOR hMon, HDC, LPRECT, LPARAM lParam) {
    auto* list = reinterpret_cast<QVector<MonitorSnapshot>*>(lParam);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        return TRUE;
    }

    UINT dpiX = 96;
    UINT dpiY = 96;
    if (FAILED(GetDpiForMonitor(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY))) {
        dpiX = 96;
    }

    MonitorSnapshot snap;
    snap.deviceName = QString::fromWCharArray(mi.szDevice);
    snap.monitorRect = QRect(mi.rcMonitor.left, mi.rcMonitor.top,
                             mi.rcMonitor.right - mi.rcMonitor.left,
                             mi.rcMonitor.bottom - mi.rcMonitor.top);
    snap.workRect = QRect(mi.rcWork.left, mi.rcWork.top,
                          mi.rcWork.right - mi.rcWork.left,
                          mi.rcWork.bottom - mi.rcWork.top);
    snap.dpi = static_cast<int>(dpiX > 0 ? dpiX : 96);
    snap.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    list->append(snap);
    return TRUE;
}

}  // namespace

DisplayTopology buildDisplayTopology(const QVector<MonitorSnapshot>& rawMonitors) {
    DisplayTopology topo;
    if (rawMonitors.isEmpty()) {
        return topo;
    }

    QVector<MonitorSnapshot> sorted = rawMonitors;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MonitorSnapshot& a, const MonitorSnapshot& b) {
        if (a.primary != b.primary) {
            return a.primary > b.primary;
        }
        if (a.monitorRect.left() != b.monitorRect.left()) {
            return a.monitorRect.left() < b.monitorRect.left();
        }
        if (a.monitorRect.top() != b.monitorRect.top()) {
            return a.monitorRect.top() < b.monitorRect.top();
        }
        if (a.monitorRect.width() != b.monitorRect.width()) {
            return a.monitorRect.width() > b.monitorRect.width();
        }
        return a.monitorRect.height() > b.monitorRect.height();
    });

    QStringList fpParts;
    QStringList labelParts;
    for (int i = 0; i < sorted.size(); ++i) {
        const auto& m = sorted[i];
        const QString prefix = m.primary ? QStringLiteral("P") : QStringLiteral("S");
        fpParts.append(QStringLiteral("%1_%2x%3@%4")
                           .arg(prefix)
                           .arg(m.monitorRect.width())
                           .arg(m.monitorRect.height())
                           .arg(m.dpi));
        labelParts.append(QStringLiteral("%1×%2 (%3%)")
                              .arg(m.monitorRect.width())
                              .arg(m.monitorRect.height())
                              .arg(m.scalePercent()));
    }

    const MonitorSnapshot& primary = sorted.first();
    topo.fingerprint = fpParts.join(QStringLiteral("__"));
    topo.readableLabel = labelParts.join(QStringLiteral(" + "));
    topo.primaryWidth = primary.monitorRect.width();
    topo.primaryHeight = primary.monitorRect.height();
    topo.primaryDpi = primary.dpi;
    topo.primaryWorkRect = primary.workRect.isValid() ? primary.workRect : primary.monitorRect;
    topo.monitors = sorted;
    return topo;
}

DisplayTopology queryCurrentDisplayTopology() {
    QVector<MonitorSnapshot> list;
    EnumDisplayMonitors(nullptr, nullptr, enumMonitorsProc, reinterpret_cast<LPARAM>(&list));
    return buildDisplayTopology(list);
}

DisplayMonitor::DisplayMonitor(int debounceMs, QObject* parent)
    : QObject(parent)
    , m_debounceMs(qBound(200, debounceMs, 10000)) {
    m_debounceTimer.setSingleShot(true);
    connect(&m_debounceTimer, &QTimer::timeout, this, &DisplayMonitor::onDebounceTimeout);
    m_currentTopology = queryCurrentDisplayTopology();
    m_lastSettledFingerprint = m_currentTopology.fingerprint;

    m_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    // 不可见顶层窗口：专门接收 Windows 发给顶层窗口的 WM_DISPLAYCHANGE / WM_SETTINGCHANGE 等广播
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &DisplayMonitor::broadcastWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kBroadcastWndClass;
    RegisterClassExW(&wc);

    m_broadcastHwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kBroadcastWndClass,
        L"",
        WS_POPUP,
        0, 0, 0, 0,
        nullptr,
        nullptr,
        hInst,
        this);

    // Qt QScreen 信号双保险
    if (auto* guiApp = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        for (QScreen* s : guiApp->screens()) {
            attachScreenSignals(s);
        }
        connect(guiApp, &QGuiApplication::screenAdded, this, [this](QScreen* s) {
            attachScreenSignals(s);
            scheduleTransition();
        });
        connect(guiApp, &QGuiApplication::screenRemoved, this, [this](QScreen*) {
            scheduleTransition();
        });
        connect(guiApp, &QGuiApplication::primaryScreenChanged, this, [this](QScreen*) {
            scheduleTransition();
        });
    }
}

DisplayMonitor::~DisplayMonitor() {
    if (m_broadcastHwnd) {
        DestroyWindow(m_broadcastHwnd);
        m_broadcastHwnd = nullptr;
    }
}

void DisplayMonitor::attachScreenSignals(QScreen* screen) {
    if (!screen) {
        return;
    }
    connect(screen, &QScreen::geometryChanged, this, [this](const QRect&) { scheduleTransition(); });
    connect(screen, &QScreen::availableGeometryChanged, this, [this](const QRect&) { scheduleTransition(); });
    connect(screen, &QScreen::logicalDotsPerInchChanged, this, [this](qreal) { scheduleTransition(); });
}

void DisplayMonitor::scheduleTransition() {
    emit displayChangeStarted();
    m_debounceTimer.start(m_debounceMs);
}

void DisplayMonitor::setDebounceMs(int debounceMs) {
    m_debounceMs = qBound(200, debounceMs, 10000);
}

DisplayTopology DisplayMonitor::refreshNow() {
    DisplayTopology updated = queryCurrentDisplayTopology();
    const bool changed = (updated.fingerprint != m_currentTopology.fingerprint);
    m_currentTopology = updated;
    if (changed) {
        emit topologyChanged(m_currentTopology);
    }
    return m_currentTopology;
}

void DisplayMonitor::triggerImmediateSettle() {
    m_debounceTimer.stop();
    onDebounceTimeout();
}

LRESULT CALLBACK DisplayMonitor::broadcastWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<DisplayMonitor*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<DisplayMonitor*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (self) {
        switch (msg) {
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
        case WM_DEVICECHANGE:
            self->scheduleTransition();
            break;
        case WM_SETTINGCHANGE:
            if (wParam == SPI_SETWORKAREA || wParam == 0) {
                self->scheduleTransition();
            }
            break;
        default:
            if (self->m_taskbarCreatedMsg != 0 && msg == self->m_taskbarCreatedMsg) {
                emit self->taskbarCreated();
            }
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool DisplayMonitor::nativeEventFilter(const QByteArray& eventType, void* message, qintptr*) {
    if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
        return false;
    }
    auto* msg = static_cast<MSG*>(message);
    if (!msg) {
        return false;
    }

    switch (msg->message) {
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
    case WM_DEVICECHANGE:
        scheduleTransition();
        break;
    case WM_SETTINGCHANGE:
        if (msg->wParam == SPI_SETWORKAREA || msg->wParam == 0) {
            scheduleTransition();
        }
        break;
    default:
        break;
    }
    return false;
}

void DisplayMonitor::onDebounceTimeout() {
    DisplayTopology updated = queryCurrentDisplayTopology();
    if (!updated.isValid()) {
        return;
    }

    const bool fpChanged = (updated.fingerprint != m_lastSettledFingerprint);
    const bool uiChanged = (updated.fingerprint != m_currentTopology.fingerprint);
    m_currentTopology = updated;

    if (uiChanged) {
        emit topologyChanged(m_currentTopology);
    }
    if (fpChanged) {
        m_lastSettledFingerprint = m_currentTopology.fingerprint;
        emit topologySettled(m_currentTopology);
    }
}

}  // namespace desklock
