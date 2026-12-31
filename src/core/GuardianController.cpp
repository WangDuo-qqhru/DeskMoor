#include "GuardianController.h"
#include "AutostartManager.h"

#include <QCoreApplication>

namespace desklock {

GuardianController::GuardianController(ConfigStore& store,
                                       DesktopService& service,
                                       DisplayMonitor& monitor,
                                       DesktopChangeWatcher& watcher,
                                       HotkeyManager& hotkeys,
                                       QString exePath,
                                       QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_service(service)
    , m_monitor(monitor)
    , m_watcher(watcher)
    , m_hotkeys(hotkeys)
    , m_exePath(std::move(exePath)) {
    connect(&m_monitor, &DisplayMonitor::displayChangeStarted,
            this, &GuardianController::onDisplayChangeStarted);
    connect(&m_monitor, &DisplayMonitor::topologySettled,
            this, &GuardianController::onTopologySettled);
    connect(&m_watcher, &DesktopChangeWatcher::desktopChangeSettled,
            this, &GuardianController::onDesktopChangeSettled);
}

void GuardianController::saveCurrentLayout() {
    m_watcher.pauseForGuard(4000);
    const DisplayTopology topo = m_monitor.refreshNow();
    LayoutProfile saved;
    QString err;
    if (!m_service.saveCurrentLayout(topo, QString(), saved, err)) {
        emit userFeedback(QStringLiteral("DeskLock 保存失败"),
                          QStringLiteral("保存失败：%1").arg(err), true, false);
        return;
    }
    emit profilesUpdated(saved.fingerprint);
    emit userFeedback(QStringLiteral("DeskLock 已锁定当前布局"),
                      QStringLiteral("已锁定当前屏幕布局（共 %1 个图标）").arg(saved.icons.size()),
                      false, false);
}

void GuardianController::restoreLayout(const QString& fingerprint) {
    m_watcher.pauseForGuard(5000);
    const DisplayTopology topo = m_monitor.currentTopology();
    const QString targetFp = fingerprint.isEmpty() ? topo.fingerprint : fingerprint;

    const RestoreResult res = m_service.restoreLayout(targetFp, topo);
    if (!res.success) {
        emit userFeedback(QStringLiteral("DeskLock 恢复失败"),
                          QStringLiteral("恢复失败：%1").arg(res.errorMessage), true, false);
        return;
    }
    emit undoAvailabilityChanged(m_service.canUndoLastRestore());
    emit userFeedback(QStringLiteral("DeskLock 已恢复布局"),
                      QStringLiteral("已归位 %1 个图标（新增避让 %2 个）")
                          .arg(res.restoredCount)
                          .arg(res.placedNewCount),
                      false, false);
}

void GuardianController::undoLastRestore() {
    m_watcher.pauseForGuard(5000);
    const RestoreResult res = m_service.undoLastRestore();
    if (!res.success) {
        emit userFeedback(QStringLiteral("DeskLock 撤销提示"), res.errorMessage, true, false);
        return;
    }
    emit undoAvailabilityChanged(m_service.canUndoLastRestore());
    emit userFeedback(QStringLiteral("DeskLock 已撤销恢复"),
                      QStringLiteral("已撤销恢复，还原 %1 个图标至此前位置").arg(res.restoredCount),
                      false, false);
}

void GuardianController::setAutoRestoreEnabled(bool enabled) {
    AppSettings s = m_store.settings();
    if (s.autoRestoreOnDisplayChange != enabled) {
        s.autoRestoreOnDisplayChange = enabled;
        QString err;
        m_store.updateSettings(s, err);
    }
    emit autoRestoreChanged(enabled);
}

void GuardianController::setAutostartEnabled(bool enabled) {
    QString err;
    const QString exe = m_exePath.isEmpty() ? QCoreApplication::applicationFilePath() : m_exePath;
    if (!AutostartManager::setEnabled(enabled, exe, err)) {
        emit userFeedback(QStringLiteral("DeskLock 自启设置失败"), err, true, false);
        return;
    }
    emit autostartChanged(enabled);
    emit userFeedback(QStringLiteral("DeskLock 自启设置"),
                      enabled ? QStringLiteral("已开启开机静默自启") : QStringLiteral("已关闭开机自启"),
                      false, false);
}

void GuardianController::applySettings(const AppSettings& newSettings, bool autostartEnabled) {
    QString err;
    if (!m_store.updateSettings(newSettings, err)) {
        emit userFeedback(QStringLiteral("DeskLock 设置保存失败"), err, true, false);
        return;
    }
    m_monitor.setDebounceMs(newSettings.debounceMs);
    m_watcher.setDebounceSec(newSettings.autoSaveDebounceSec);
    emit autoRestoreChanged(newSettings.autoRestoreOnDisplayChange);

    QStringList hkWarn;
    m_hotkeys.applyBindings(newSettings.hotkeys, hkWarn);

    const QString exe = m_exePath.isEmpty() ? QCoreApplication::applicationFilePath() : m_exePath;
    if (AutostartManager::isEnabled() != autostartEnabled) {
        QString asErr;
        AutostartManager::setEnabled(autostartEnabled, exe, asErr);
        emit autostartChanged(autostartEnabled);
    }

    emit settingsUpdated();
    if (!hkWarn.isEmpty()) {
        emit userFeedback(QStringLiteral("DeskLock 快捷键提醒"), hkWarn.first(), true, false);
    } else {
        emit userFeedback(QStringLiteral("DeskLock 设置已生效"),
                          QStringLiteral("设置与快捷键已应用生效"), false, false);
    }
}

void GuardianController::runStartupAutoSaveCheck() {
    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnNewDisplay) {
        return;
    }
    const DisplayTopology topo = m_monitor.currentTopology();
    if (!topo.isValid() || m_store.profileByFingerprint(topo.fingerprint).has_value()) {
        return;
    }
    LayoutProfile saved;
    QString err;
    if (m_service.tryAutoSaveIfChanged(topo, true, false, saved, err) == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(5000);
        emit profilesUpdated(saved.fingerprint);
        const QString msg = QStringLiteral("已为当前屏幕 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(topo.readableLabel)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动保存初始布局"),
                          msg, false, s.showToastNotifications);
    }
}

void GuardianController::onDisplayChangeStarted() {
    m_watcher.pauseForGuard(10000);
}

void GuardianController::onTopologySettled(const DisplayTopology& topo) {
    emit profilesUpdated(topo.fingerprint);

    const AppSettings s = m_store.settings();
    if (m_store.profileByFingerprint(topo.fingerprint).has_value()) {
        if (!s.autoRestoreOnDisplayChange) {
            return;
        }
        m_watcher.pauseForGuard(8000);
        const RestoreResult res = m_service.restoreLayout(topo.fingerprint, topo);
        if (res.success) {
            emit undoAvailabilityChanged(m_service.canUndoLastRestore());
            const QString msg = QStringLiteral("已切换至 %1，自动归位 %2 个桌面图标")
                                    .arg(topo.readableLabel)
                                    .arg(res.restoredCount);
            emit userFeedback(QStringLiteral("DeskLock 已自动恢复布局"),
                              msg, false, s.showToastNotifications);
        }
        return;
    }

    if (!s.autoSaveOnNewDisplay) {
        return;
    }
    LayoutProfile saved;
    QString err;
    if (m_service.tryAutoSaveIfChanged(topo, true, false, saved, err) == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(5000);
        emit profilesUpdated(saved.fingerprint);
        const QString msg = QStringLiteral("已为新分辨率 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(topo.readableLabel)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动保存新屏幕布局"),
                          msg, false, s.showToastNotifications);
    }
}

void GuardianController::onDesktopChangeSettled() {
    if (m_watcher.isGuarded()) {
        return;
    }
    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnDesktopChange) {
        return;
    }
    const DisplayTopology liveTopo = m_monitor.refreshNow();
    if (!liveTopo.isValid()) {
        return;
    }

    LayoutProfile saved;
    QString err;
    const AutoSaveOutcome outcome = m_service.tryAutoSaveIfChanged(
        liveTopo, s.autoSaveOnNewDisplay, true, saved, err);
    if (outcome == AutoSaveOutcome::SavedNewProfile || outcome == AutoSaveOutcome::UpdatedExisting) {
        m_watcher.pauseForGuard(3000);
        emit profilesUpdated(saved.fingerprint);
        const QString title = (outcome == AutoSaveOutcome::SavedNewProfile)
            ? QStringLiteral("DeskLock 已自动保存新屏幕布局")
            : QStringLiteral("DeskLock 已自动更新当前布局");
        const QString msg = QStringLiteral("检测到桌面图标变动，已自动保存至「%1」（共 %2 个图标）")
                                .arg(saved.alias.isEmpty() ? saved.readableLabel : saved.alias)
                                .arg(saved.icons.size());
        emit userFeedback(title, msg, false, s.showToastNotifications);
    }
}

}  // namespace desklock
