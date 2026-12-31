#pragma once

#include "ConfigStore.h"
#include "DesktopChangeWatcher.h"
#include "DesktopService.h"
#include "DisplayMonitor.h"
#include "HotkeyManager.h"

#include <QObject>

namespace desklock {

class GuardianController : public QObject {
    Q_OBJECT

public:
    GuardianController(ConfigStore& store,
                       DesktopService& service,
                       DisplayMonitor& monitor,
                       DesktopChangeWatcher& watcher,
                       HotkeyManager& hotkeys,
                       QString exePath = QString(),
                       QObject* parent = nullptr);

public slots:
    void saveCurrentLayout();
    void restoreLayout(const QString& fingerprint = QString());
    void undoLastRestore();
    void setAutoRestoreEnabled(bool enabled);
    void setAutostartEnabled(bool enabled);
    void applySettings(const desklock::AppSettings& newSettings, bool autostartEnabled);
    void runStartupAutoSaveCheck();

    void onDisplayChangeStarted();
    void onTopologySettled(const desklock::DisplayTopology& topo);
    void onDesktopChangeSettled();

signals:
    void profilesUpdated(const QString& focusFingerprint);
    void undoAvailabilityChanged(bool canUndo);
    void autoRestoreChanged(bool enabled);
    void autostartChanged(bool enabled);
    void settingsUpdated();
    void userFeedback(const QString& title, const QString& message, bool isWarning, bool showTrayNotification);

private:
    ConfigStore& m_store;
    DesktopService& m_service;
    DisplayMonitor& m_monitor;
    DesktopChangeWatcher& m_watcher;
    HotkeyManager& m_hotkeys;
    QString m_exePath;
};

}  // namespace desklock
