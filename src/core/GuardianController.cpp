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
    m_settledFingerprint = m_monitor.currentTopology().fingerprint;
    m_newDisplaySettleTimer.setSingleShot(true);
    connect(&m_newDisplaySettleTimer, &QTimer::timeout,
            this, &GuardianController::onNewDisplaySettleTimeout);

    connect(&m_monitor, &DisplayMonitor::displayChangeStarted,
            this, &GuardianController::onDisplayChangeStarted);
    connect(&m_monitor, &DisplayMonitor::topologySettled,
            this, &GuardianController::onTopologySettled);
    connect(&m_watcher, &DesktopChangeWatcher::desktopChangeSettled,
            this, &GuardianController::onDesktopChangeSettled);
}

void GuardianController::setTopologyProviderForTest(TopologyProvider provider) {
    m_topologyProvider = std::move(provider);
}

DisplayTopology GuardianController::currentLiveTopology() {
    if (m_topologyProvider) {
        return m_topologyProvider();
    }
    return m_monitor.refreshNow();
}

void GuardianController::saveCurrentLayout() {
    m_newDisplaySettleTimer.stop();
    m_pendingNewDisplayFp.clear();
    m_watcher.pauseForGuard(5000);
    const DisplayTopology topo = currentLiveTopology();
    m_settledFingerprint = topo.fingerprint;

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
    m_watcher.pauseForGuard(8000);
    const DisplayTopology topo = currentLiveTopology();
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
    m_watcher.pauseForGuard(8000);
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

void GuardianController::rollbackSelectedProfile(const QString& fingerprint) {
    if (fingerprint.isEmpty()) {
        return;
    }
    m_watcher.pauseForGuard(8000);
    LayoutProfile rolledBack;
    QString err;
    if (!m_store.rollbackProfileToPrevious(fingerprint, rolledBack, err)) {
        emit userFeedback(QStringLiteral("DeskLock 回退提示"), err, true, false);
        return;
    }
    emit profilesUpdated(rolledBack.fingerprint);

    const DisplayTopology liveTopo = currentLiveTopology();
    if (liveTopo.fingerprint == rolledBack.fingerprint) {
        const RestoreResult res = m_service.restoreLayout(rolledBack.fingerprint, liveTopo);
        if (res.success) {
            emit undoAvailabilityChanged(m_service.canUndoLastRestore());
            emit userFeedback(QStringLiteral("DeskLock 已回退上一版保存"),
                              QStringLiteral("已还原「%1」的上一版布局并归位 %2 个图标")
                                  .arg(rolledBack.alias.isEmpty() ? rolledBack.readableLabel : rolledBack.alias)
                                  .arg(res.restoredCount),
                              false, false);
            return;
        }
    }
    emit userFeedback(QStringLiteral("DeskLock 已回退上一版保存"),
                      QStringLiteral("已恢复「%1」的上一版布局记录")
                          .arg(rolledBack.alias.isEmpty() ? rolledBack.readableLabel : rolledBack.alias),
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
    if (m_transitionLocked || m_watcher.isGuarded()) {
        return;
    }
    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnNewDisplay) {
        return;
    }
    const DisplayTopology topo = currentLiveTopology();
    if (!topo.isValid() || m_store.profileByFingerprint(topo.fingerprint).has_value()) {
        return;
    }
    LayoutProfile saved;
    QString err;
    if (m_service.tryAutoSaveIfChanged(topo, true, false, saved, err) == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(8000);
        m_settledFingerprint = topo.fingerprint;
        emit profilesUpdated(saved.fingerprint);
        const QString msg = QStringLiteral("已为当前屏幕 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(topo.readableLabel)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动保存初始布局"),
                          msg, false, s.showToastNotifications);
    }
}

void GuardianController::onDisplayChangeStarted() {
    // 切屏开始：立刻开启无限期过渡锁并取消任何待保存的新屏初始建档，彻底封锁自动保存
    m_transitionLocked = true;
    m_newDisplaySettleTimer.stop();
    m_pendingNewDisplayFp.clear();
    m_watcher.pauseForGuard(20000);
}

void GuardianController::onTopologySettled(const DisplayTopology& topo) {
    if (!topo.isValid()) {
        m_transitionLocked = false;
        return;
    }
    m_newDisplaySettleTimer.stop();
    m_pendingNewDisplayFp.clear();
    m_settledFingerprint = topo.fingerprint;
    emit profilesUpdated(topo.fingerprint);

    const AppSettings s = m_store.settings();

    // 情况 A：目标屏幕已有已保存布局 —— 最高优先级：立即恢复旧配置，绝不覆写！
    if (m_store.profileByFingerprint(topo.fingerprint).has_value()) {
        if (s.autoRestoreOnDisplayChange) {
            m_watcher.pauseForGuard(15000);
            const RestoreResult res = m_service.restoreLayout(topo.fingerprint, topo);
            m_transitionLocked = false;
            m_watcher.pauseForGuard(15000);
            if (res.success) {
                emit undoAvailabilityChanged(m_service.canUndoLastRestore());
                const QString msg = QStringLiteral("已切换至 %1，自动归位 %2 个桌面图标")
                                        .arg(topo.readableLabel)
                                        .arg(res.restoredCount);
                emit userFeedback(QStringLiteral("DeskLock 已自动恢复布局"),
                                  msg, false, s.showToastNotifications);
            }
        } else {
            m_transitionLocked = false;
            m_watcher.pauseForGuard(15000);
        }
        return;
    }

    // 情况 B：目标屏幕从未保存过 —— 不在过渡期立即保存，延迟 15 秒确认屏幕稳定且未切走后再建档
    m_transitionLocked = false;
    m_watcher.pauseForGuard(15000);
    if (s.autoSaveOnNewDisplay) {
        m_pendingNewDisplayFp = topo.fingerprint;
        m_pendingNewDisplayTopo = topo;
        m_newDisplaySettleTimer.start(15000);
    }
}

void GuardianController::onNewDisplaySettleTimeout() {
    if (m_transitionLocked || m_pendingNewDisplayFp.isEmpty()) {
        return;
    }
    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnNewDisplay) {
        return;
    }
    const DisplayTopology liveTopo = currentLiveTopology();
    if (!liveTopo.isValid() || liveTopo.fingerprint != m_pendingNewDisplayFp) {
        return;
    }
    if (m_store.profileByFingerprint(liveTopo.fingerprint).has_value()) {
        return;
    }
    LayoutProfile saved;
    QString err;
    if (m_service.tryAutoSaveIfChanged(liveTopo, true, false, saved, err) == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(8000);
        emit profilesUpdated(saved.fingerprint);
        const QString msg = QStringLiteral("已为新分辨率 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(liveTopo.readableLabel)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动保存新屏幕布局"),
                          msg, false, s.showToastNotifications);
    }
}

void GuardianController::onDesktopChangeSettled() {
    if (m_transitionLocked || m_watcher.isGuarded()) {
        return;
    }

    const DisplayTopology liveTopo = currentLiveTopology();
    if (!liveTopo.isValid()) {
        return;
    }

    // 核心防误覆盖硬门禁：若检测到当前屏幕指纹与已稳定指纹不一致，说明切屏刚发生但通知尚未结算，
    // 严禁执行任何自动保存！立即转为执行切屏恢复流程。
    if (liveTopo.fingerprint != m_settledFingerprint) {
        m_transitionLocked = true;
        m_watcher.pauseForGuard(15000);
        onTopologySettled(liveTopo);
        return;
    }

    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnDesktopChange) {
        return;
    }
    // 稳定期仅更新已存在的布局档，不绕过 15 秒新屏确认直接建新档
    if (!m_store.profileByFingerprint(liveTopo.fingerprint).has_value()) {
        return;
    }

    LayoutProfile saved;
    QString err;
    const AutoSaveOutcome outcome = m_service.tryAutoSaveIfChanged(
        liveTopo, false, true, saved, err);
    if (outcome == AutoSaveOutcome::UpdatedExisting) {
        m_watcher.pauseForGuard(4000);
        emit profilesUpdated(saved.fingerprint);
        const QString msg = QStringLiteral("检测到桌面图标变动，已自动保存至「%1」（共 %2 个图标）")
                                .arg(saved.alias.isEmpty() ? saved.readableLabel : saved.alias)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动更新当前布局"),
                          msg, false, s.showToastNotifications);
    }
}

}  // namespace desklock
