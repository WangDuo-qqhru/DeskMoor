#pragma once

#include "Models.h"

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QTimer>

#include <windows.h>

class QScreen;

namespace deskmoor {

DisplayTopology buildDisplayTopology(const QVector<MonitorSnapshot>& rawMonitors);
DisplayMode detectCurrentDisplayMode();
DisplayTopology queryCurrentDisplayTopology();

class DisplayMonitor : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    explicit DisplayMonitor(int debounceMs = 600, QObject* parent = nullptr);
    ~DisplayMonitor() override;

    static bool isFullscreenOrBusy();

    void setDebounceMs(int debounceMs);
    int debounceMs() const { return m_debounceMs; }

    DisplayTopology currentTopology() const { return m_currentTopology; }
    QString lastSettledFingerprint() const { return m_lastSettledFingerprint; }
    DisplayTopology refreshNow();
    void triggerImmediateSettle();

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

signals:
    void displayChangeStarted();
    void displayTransitionCancelled();
    void topologyChanged(const deskmoor::DisplayTopology& topology);
    void topologySettled(const deskmoor::DisplayTopology& topology);
    void sessionResumedOrUnlocked();
    void taskbarCreated();

private slots:
    void onDebounceTimeout();
    void scheduleTransition();

private:
    static LRESULT CALLBACK broadcastWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void attachScreenSignals(QScreen* screen);

    int m_debounceMs = 600;
    DisplayTopology m_currentTopology;
    QString m_lastSettledFingerprint;
    QTimer m_debounceTimer;
    HWND m_broadcastHwnd = nullptr;
    UINT m_taskbarCreatedMsg = 0;
};

}  // namespace deskmoor
