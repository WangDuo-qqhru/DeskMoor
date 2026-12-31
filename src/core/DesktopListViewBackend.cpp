#include "DesktopListViewBackend.h"

#include <windows.h>
#include <commctrl.h>

namespace desklock {

namespace {

HWND findDesktopListView() {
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
    return defView ? FindWindowExW(defView, nullptr, L"SysListView32", L"FolderView") : nullptr;
}

bool sendMsgWithTimeout(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, DWORD_PTR* outRes = nullptr) {
    DWORD_PTR res = 0;
    const LRESULT ok = SendMessageTimeoutW(
        hwnd, msg, wp, lp, SMTO_ABORTIFHUNG | SMTO_BLOCK, 1500, &res);
    if (ok == 0) {
        return false;
    }
    if (outRes) {
        *outRes = res;
    }
    return true;
}

}  // namespace

bool DesktopListViewBackend::listIcons(QVector<DesktopIconItem>& outIcons, QString& outError) {
    outIcons.clear();
    HWND lv = findDesktopListView();
    if (!lv) {
        outError = QStringLiteral("未找到桌面 SysListView32 句柄");
        return false;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(lv, &pid);
    HANDLE hProc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE, FALSE, pid);
    if (!hProc) {
        outError = QStringLiteral("打开 explorer.exe 句柄失败");
        return false;
    }

    DWORD_PTR rawCount = 0;
    if (!sendMsgWithTimeout(lv, LVM_GETITEMCOUNT, 0, 0, &rawCount)) {
        CloseHandle(hProc);
        outError = QStringLiteral("桌面 ListView 响应超时");
        return false;
    }
    const int count = static_cast<int>(rawCount);
    constexpr SIZE_T kTextMax = 512;
    void* remotePt = VirtualAllocEx(hProc, nullptr, sizeof(POINT), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    void* remoteItem = VirtualAllocEx(hProc, nullptr, sizeof(LVITEMW), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    void* remoteText = VirtualAllocEx(hProc, nullptr, kTextMax * sizeof(wchar_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    if (!remotePt || !remoteItem || !remoteText) {
        if (remotePt) VirtualFreeEx(hProc, remotePt, 0, MEM_RELEASE);
        if (remoteItem) VirtualFreeEx(hProc, remoteItem, 0, MEM_RELEASE);
        if (remoteText) VirtualFreeEx(hProc, remoteText, 0, MEM_RELEASE);
        CloseHandle(hProc);
        outError = QStringLiteral("分配远程读取缓冲区失败");
        return false;
    }

    outIcons.reserve(count);
    for (int i = 0; i < count; ++i) {
        POINT pt{};
        if (!sendMsgWithTimeout(lv, LVM_GETITEMPOSITION, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(remotePt))) {
            continue;
        }
        ReadProcessMemory(hProc, remotePt, &pt, sizeof(POINT), nullptr);

        LVITEMW lvi{};
        lvi.mask = LVIF_TEXT;
        lvi.iItem = i;
        lvi.iSubItem = 0;
        lvi.pszText = static_cast<LPWSTR>(remoteText);
        lvi.cchTextMax = static_cast<int>(kTextMax);
        WriteProcessMemory(hProc, remoteItem, &lvi, sizeof(LVITEMW), nullptr);
        if (!sendMsgWithTimeout(lv, LVM_GETITEMTEXTW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(remoteItem))) {
            continue;
        }

        wchar_t buf[kTextMax]{};
        ReadProcessMemory(hProc, remoteText, buf, sizeof(buf), nullptr);
        const QString name = QString::fromWCharArray(buf);
        if (!name.isEmpty()) {
            DesktopIconItem item;
            item.id = name;
            item.displayName = name;
            item.isFolder = false;
            item.pos = QPoint(pt.x, pt.y);
            outIcons.append(item);
        }
    }

    VirtualFreeEx(hProc, remotePt, 0, MEM_RELEASE);
    VirtualFreeEx(hProc, remoteItem, 0, MEM_RELEASE);
    VirtualFreeEx(hProc, remoteText, 0, MEM_RELEASE);
    CloseHandle(hProc);
    return true;
}

bool DesktopListViewBackend::applyPositions(const QHash<QString, QPoint>& targetPositions,
                                            int& outMovedCount,
                                            QString& outError) {
    outMovedCount = 0;
    QVector<DesktopIconItem> current;
    if (!listIcons(current, outError)) {
        return false;
    }
    HWND lv = findDesktopListView();
    if (!lv) {
        outError = QStringLiteral("未找到桌面 SysListView32 句柄");
        return false;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(lv, &pid);
    HANDLE hProc = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE, FALSE, pid);
    void* remotePt = hProc ? VirtualAllocEx(hProc, nullptr, sizeof(POINT), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE) : nullptr;

    sendMsgWithTimeout(lv, WM_SETREDRAW, FALSE, 0);
    for (int i = 0; i < current.size(); ++i) {
        auto it = targetPositions.constFind(current[i].id);
        if (it == targetPositions.constEnd()) {
            it = targetPositions.constFind(current[i].displayName);
        }
        if (it != targetPositions.constEnd()) {
            bool moved = false;
            if (hProc && remotePt) {
                POINT pt{it.value().x(), it.value().y()};
                if (WriteProcessMemory(hProc, remotePt, &pt, sizeof(POINT), nullptr)) {
                    moved = sendMsgWithTimeout(lv, LVM_SETITEMPOSITION32, static_cast<WPARAM>(i),
                                               reinterpret_cast<LPARAM>(remotePt));
                }
            } else {
                moved = sendMsgWithTimeout(lv, LVM_SETITEMPOSITION32, static_cast<WPARAM>(i),
                                           MAKELPARAM(it.value().x(), it.value().y()));
            }
            if (moved) {
                ++outMovedCount;
            }
        }
    }
    sendMsgWithTimeout(lv, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(lv, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    if (remotePt) VirtualFreeEx(hProc, remotePt, 0, MEM_RELEASE);
    if (hProc) CloseHandle(hProc);
    return true;
}

bool DesktopListViewBackend::isAutoArrangeEnabled(bool& outEnabled, QString& outError) {
    HWND lv = findDesktopListView();
    if (!lv) {
        outError = QStringLiteral("未找到桌面 SysListView32 句柄");
        return false;
    }
    const LONG_PTR style = GetWindowLongPtrW(lv, GWL_STYLE);
    outEnabled = (style & LVS_AUTOARRANGE) != 0;
    return true;
}

bool DesktopListViewBackend::setAutoArrangeEnabled(bool enabled, QString& outError) {
    HWND lv = findDesktopListView();
    if (!lv) {
        outError = QStringLiteral("未找到桌面 SysListView32 句柄");
        return false;
    }
    LONG_PTR style = GetWindowLongPtrW(lv, GWL_STYLE);
    if (enabled) {
        style |= LVS_AUTOARRANGE;
    } else {
        style &= ~LVS_AUTOARRANGE;
    }
    SetWindowLongPtrW(lv, GWL_STYLE, style);
    return true;
}

}  // namespace desklock
