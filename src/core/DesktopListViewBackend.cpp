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

    const int count = static_cast<int>(SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0));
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
        SendMessageW(lv, LVM_GETITEMPOSITION, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(remotePt));
        ReadProcessMemory(hProc, remotePt, &pt, sizeof(POINT), nullptr);

        LVITEMW lvi{};
        lvi.mask = LVIF_TEXT;
        lvi.iItem = i;
        lvi.iSubItem = 0;
        lvi.pszText = static_cast<LPWSTR>(remoteText);
        lvi.cchTextMax = static_cast<int>(kTextMax);
        WriteProcessMemory(hProc, remoteItem, &lvi, sizeof(LVITEMW), nullptr);
        SendMessageW(lv, LVM_GETITEMTEXTW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(remoteItem));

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

    SendMessageW(lv, WM_SETREDRAW, FALSE, 0);
    for (int i = 0; i < current.size(); ++i) {
        auto it = targetPositions.constFind(current[i].id);
        if (it == targetPositions.constEnd()) {
            it = targetPositions.constFind(current[i].displayName);
        }
        if (it != targetPositions.constEnd()) {
            SendMessageW(lv, LVM_SETITEMPOSITION32, static_cast<WPARAM>(i),
                         MAKELPARAM(it.value().x(), it.value().y()));
            ++outMovedCount;
        }
    }
    SendMessageW(lv, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(lv, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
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
