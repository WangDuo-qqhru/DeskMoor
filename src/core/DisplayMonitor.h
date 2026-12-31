#pragma once

#include "Models.h"

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QTimer>

namespace desklock {

DisplayTopology buildDisplayTopology(const QVector<MonitorSnapshot>& rawMonitors);
DisplayTopology queryCurrentDisplayTopology();

class DisplayMonitor : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    explicit DisplayMonitor(int debounceMs = 1500, QObject* parent = nullptr);

    void setDebounceMs(int debounceMs);
    int debounceMs() const { return m_debounceMs; }

    DisplayTopology currentTopology() const { return m_currentTopology; }
    DisplayTopology refreshNow();

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

signals:
    void displayChangeStarted();
    void topologyChanged(const desklock::DisplayTopology& topology);
    void topologySettled(const desklock::DisplayTopology& topology);

private slots:
    void onDebounceTimeout();

private:
    int m_debounceMs = 1500;
    DisplayTopology m_currentTopology;
    QString m_lastSettledFingerprint;
    QTimer m_debounceTimer;
};

}  // namespace desklock
