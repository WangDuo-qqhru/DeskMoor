#pragma once

#include "ConfigStore.h"
#include "DesktopChangeWatcher.h"
#include "DesktopService.h"
#include "DisplayMonitor.h"
#include "HotkeyManager.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>

namespace deskmoor {

class GuardianController : public QObject {
    Q_OBJECT

public:
    using TopologyProvider = std::function<DisplayTopology()>;
    using FullscreenProvider = std::function<bool()>;

    GuardianController(ConfigStore& store,
                       DesktopService& service,
                       DisplayMonitor& monitor,
                       DesktopChangeWatcher& watcher,
                       HotkeyManager& hotkeys,
                       QString exePath = QString(),
                       QObject* parent = nullptr);

    void setTopologyProviderForTest(TopologyProvider provider);
    void setFullscreenProviderForTest(FullscreenProvider provider);
    void setMinStableMsForTest(int ms) { m_minStableMsForAutoSave = ms; }
    bool isTransitionLocked() const { return m_transitionLocked; }
    QString settledFingerprint() const { return m_settledFingerprint; }

public slots:
    void saveCurrentLayout();
    void saveCurrentAsCustomProfile(const QString& alias);
    void restoreLayout(const QString& profileIdOrFingerprint = QString());
    void undoLastRestore();
    void rollbackSelectedProfile(const QString& profileIdOrFp);
    void setAutoRestoreEnabled(bool enabled);
    void setAutostartEnabled(bool enabled);
    void applySettings(const deskmoor::AppSettings& newSettings, bool autostartEnabled);
    void runStartupAutoSaveCheck();

    void onDisplayChangeStarted();
    void onDisplayTransitionCancelled();
    void onTopologySettled(const deskmoor::DisplayTopology& topo);
    void onDesktopChangeSettled();
    void onSessionResumedOrUnlocked();

signals:
    void profilesUpdated(const QString& focusFingerprint);
    void undoAvailabilityChanged(bool canUndo);
    void autoRestoreChanged(bool enabled);
    void autostartChanged(bool enabled);
    void settingsUpdated();
    void userFeedback(const QString& title, const QString& message, bool isWarning, bool showTrayNotification);

private slots:
    void onNewDisplaySettleTimeout();
    void onVerifyRestoreTimeout();

private:
    DisplayTopology currentLiveTopology();
    bool isFullscreenBusy() const;

    ConfigStore& m_store;
    DesktopService& m_service;
    DisplayMonitor& m_monitor;
    DesktopChangeWatcher& m_watcher;
    HotkeyManager& m_hotkeys;
    QString m_exePath;
    TopologyProvider m_topologyProvider;
    FullscreenProvider m_fullscreenProvider;

    QString m_settledFingerprint;
    bool m_transitionLocked = false;
    QElapsedTimer m_stableClock;
    qint64 m_settledAtMs = 0;
    int m_minStableMsForAutoSave = 30000;
    QTimer m_newDisplaySettleTimer;
    QString m_pendingNewDisplayFp;
    DisplayTopology m_pendingNewDisplayTopo;
    QTimer m_verifyRestoreTimer;
    QString m_verifyProfileKey;
    DisplayTopology m_verifyTopo;
};

}  // namespace deskmoor
