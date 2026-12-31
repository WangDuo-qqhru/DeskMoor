#include "DisplayMonitor.h"

#include <windows.h>
#include <shellscalingapi.h>

#include <algorithm>

namespace desklock {

namespace {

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
        emit displayChangeStarted();
        m_debounceTimer.start(m_debounceMs);
        break;
    case WM_SETTINGCHANGE:
        if (msg->wParam == SPI_SETWORKAREA || msg->wParam == 0) {
            emit displayChangeStarted();
            m_debounceTimer.start(m_debounceMs);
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
