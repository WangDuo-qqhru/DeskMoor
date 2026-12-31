#undef WIN32_LEAN_AND_MEAN
#include "DesktopComBackend.h"

#include <windows.h>
#include <objbase.h>
#include <ole2.h>
#include <oaidl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <exdisp.h>
#include <shlwapi.h>
#include <wrl/client.h>

#include <vector>

namespace deskmoor {

namespace {

using Microsoft::WRL::ComPtr;

struct DesktopViewContext {
    ComPtr<IFolderView> folderView;
    ComPtr<IFolderView2> folderView2;
    ComPtr<IShellFolder> shellFolder;
};

QString strRetToQString(PCUITEMID_CHILD pidl, STRRET& sr) {
    PWSTR psz = nullptr;
    if (SUCCEEDED(StrRetToStrW(&sr, pidl, &psz)) && psz) {
        QString res = QString::fromWCharArray(psz);
        CoTaskMemFree(psz);
        return res;
    }
    return {};
}

bool acquireDesktopView(DesktopViewContext& ctx, QString& outError) {
    ComPtr<IShellWindows> shellWindows;
    HRESULT hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER,
                                  IID_PPV_ARGS(&shellWindows));
    if (FAILED(hr) || !shellWindows) {
        outError = QStringLiteral("无法连接 IShellWindows (0x%1)").arg(static_cast<uint>(hr), 8, 16, QLatin1Char('0'));
        return false;
    }

    VARIANT vtLoc{};
    VariantInit(&vtLoc);
    vtLoc.vt = VT_I4;
    vtLoc.lVal = CSIDL_DESKTOP;

    VARIANT vtEmpty{};
    VariantInit(&vtEmpty);

    long hwnd = 0;
    ComPtr<IDispatch> disp;
    hr = shellWindows->FindWindowSW(&vtLoc, &vtEmpty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &disp);
    if (FAILED(hr) || !disp) {
        outError = QStringLiteral("未能定位桌面 Shell 视图 (0x%1)").arg(static_cast<uint>(hr), 8, 16, QLatin1Char('0'));
        return false;
    }

    ComPtr<IServiceProvider> sp;
    hr = disp.As(&sp);
    if (FAILED(hr) || !sp) {
        outError = QStringLiteral("获取 IServiceProvider 失败");
        return false;
    }

    ComPtr<IShellBrowser> browser;
    hr = sp->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser));
    if (FAILED(hr) || !browser) {
        outError = QStringLiteral("获取 IShellBrowser 失败");
        return false;
    }

    ComPtr<IShellView> shellView;
    hr = browser->QueryActiveShellView(&shellView);
    if (FAILED(hr) || !shellView) {
        outError = QStringLiteral("获取 IShellView 失败");
        return false;
    }

    hr = shellView.As(&ctx.folderView);
    if (FAILED(hr) || !ctx.folderView) {
        outError = QStringLiteral("获取 IFolderView 失败");
        return false;
    }

    shellView.As(&ctx.folderView2);
    hr = ctx.folderView->GetFolder(IID_PPV_ARGS(&ctx.shellFolder));
    if (FAILED(hr) || !ctx.shellFolder) {
        outError = QStringLiteral("获取 IShellFolder 失败");
        return false;
    }

    return true;
}

}  // namespace

bool DesktopComBackend::listIcons(QVector<DesktopIconItem>& outIcons, QString& outError) {
    outIcons.clear();
    DesktopViewContext ctx;
    if (!acquireDesktopView(ctx, outError)) {
        return false;
    }

    int count = 0;
    HRESULT hr = ctx.folderView->ItemCount(SVGIO_ALLVIEW, &count);
    if (FAILED(hr)) {
        outError = QStringLiteral("读取桌面图标总数失败 (0x%1)").arg(static_cast<uint>(hr), 8, 16, QLatin1Char('0'));
        return false;
    }

    outIcons.reserve(count);
    for (int i = 0; i < count; ++i) {
        PITEMID_CHILD pidl = nullptr;
        if (FAILED(ctx.folderView->Item(i, &pidl)) || !pidl) {
            continue;
        }

        POINT pt{};
        if (SUCCEEDED(ctx.folderView->GetItemPosition(pidl, &pt))) {
            STRRET srParsing{};
            QString id;
            if (SUCCEEDED(ctx.shellFolder->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &srParsing))) {
                id = strRetToQString(pidl, srParsing);
            }

            STRRET srName{};
            QString name;
            if (SUCCEEDED(ctx.shellFolder->GetDisplayNameOf(pidl, SHGDN_NORMAL, &srName))) {
                name = strRetToQString(pidl, srName);
            }

            if (id.isEmpty()) {
                id = name;
            }
            if (name.isEmpty()) {
                name = id;
            }

            SFGAOF attrs = SFGAO_FOLDER;
            PCUITEMID_CHILD cpidl = pidl;
            ctx.shellFolder->GetAttributesOf(1, &cpidl, &attrs);

            DesktopIconItem item;
            item.id = id;
            item.displayName = name;
            item.isFolder = (attrs & SFGAO_FOLDER) != 0;
            item.pos = QPoint(pt.x, pt.y);
            outIcons.append(item);
        }

        CoTaskMemFree(pidl);
    }
    return true;
}

bool DesktopComBackend::applyPositions(const QHash<QString, QPoint>& targetPositions,
                                       int& outMovedCount,
                                       QString& outError) {
    outMovedCount = 0;
    DesktopViewContext ctx;
    if (!acquireDesktopView(ctx, outError)) {
        return false;
    }

    int count = 0;
    HRESULT hr = ctx.folderView->ItemCount(SVGIO_ALLVIEW, &count);
    if (FAILED(hr)) {
        outError = QStringLiteral("读取桌面图标总数失败");
        return false;
    }

    std::vector<PITEMID_CHILD> pidls;
    std::vector<POINT> points;
    pidls.reserve(static_cast<size_t>(count));
    points.reserve(static_cast<size_t>(count));

    for (int i = 0; i < count; ++i) {
        PITEMID_CHILD pidl = nullptr;
        if (FAILED(ctx.folderView->Item(i, &pidl)) || !pidl) {
            continue;
        }

        STRRET srParsing{};
        QString id;
        if (SUCCEEDED(ctx.shellFolder->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &srParsing))) {
            id = strRetToQString(pidl, srParsing);
        }
        if (id.isEmpty()) {
            STRRET srName{};
            if (SUCCEEDED(ctx.shellFolder->GetDisplayNameOf(pidl, SHGDN_NORMAL, &srName))) {
                id = strRetToQString(pidl, srName);
            }
        }

        auto it = targetPositions.constFind(id);
        if (it != targetPositions.constEnd()) {
            POINT curPt{};
            if (SUCCEEDED(ctx.folderView->GetItemPosition(pidl, &curPt))
                && qAbs(curPt.x - it.value().x()) <= 1
                && qAbs(curPt.y - it.value().y()) <= 1) {
                CoTaskMemFree(pidl);
                continue;
            }
            pidls.push_back(pidl);
            POINT pt{it.value().x(), it.value().y()};
            points.push_back(pt);
        } else {
            CoTaskMemFree(pidl);
        }
    }

    if (!pidls.empty()) {
        std::vector<PCUITEMID_CHILD> constPidls(pidls.begin(), pidls.end());
        hr = ctx.folderView->SelectAndPositionItems(
            static_cast<UINT>(constPidls.size()),
            constPidls.data(),
            points.data(),
            SVSI_POSITIONITEM);
        for (PITEMID_CHILD p : pidls) {
            CoTaskMemFree(p);
        }
        if (FAILED(hr)) {
            outError = QStringLiteral("批量定位桌面图标失败 (0x%1)").arg(static_cast<uint>(hr), 8, 16, QLatin1Char('0'));
            return false;
        }
        outMovedCount = static_cast<int>(pidls.size());
    }
    return true;
}

bool DesktopComBackend::isAutoArrangeEnabled(bool& outEnabled, QString& outError) {
    outEnabled = false;
    DesktopViewContext ctx;
    if (!acquireDesktopView(ctx, outError)) {
        return false;
    }
    if (!ctx.folderView2) {
        return true;
    }
    DWORD flags = 0;
    const HRESULT hr = ctx.folderView2->GetCurrentFolderFlags(&flags);
    if (FAILED(hr)) {
        outError = QStringLiteral("获取桌面视图标志失败");
        return false;
    }
    outEnabled = (flags & FWF_AUTOARRANGE) != 0;
    return true;
}

bool DesktopComBackend::setAutoArrangeEnabled(bool enabled, QString& outError) {
    DesktopViewContext ctx;
    if (!acquireDesktopView(ctx, outError)) {
        return false;
    }
    if (!ctx.folderView2) {
        outError = QStringLiteral("当前系统不支持 IFolderView2 修改排列标志");
        return false;
    }
    const DWORD value = enabled ? FWF_AUTOARRANGE : 0;
    const HRESULT hr = ctx.folderView2->SetCurrentFolderFlags(FWF_AUTOARRANGE, value);
    if (FAILED(hr)) {
        outError = QStringLiteral("修改自动排列状态失败 (0x%1)").arg(static_cast<uint>(hr), 8, 16, QLatin1Char('0'));
        return false;
    }
    return true;
}

}  // namespace deskmoor
