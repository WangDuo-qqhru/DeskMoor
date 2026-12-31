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
    m_stableClock.start();
    m_settledAtMs = 0;
    m_settledFingerprint = m_monitor.currentTopology().fingerprint;
    m_newDisplaySettleTimer.setSingleShot(true);
    connect(&m_newDisplaySettleTimer, &QTimer::timeout,
            this, &GuardianController::onNewDisplaySettleTimeout);

    m_verifyRestoreTimer.setSingleShot(true);
    connect(&m_verifyRestoreTimer, &QTimer::timeout,
            this, &GuardianController::onVerifyRestoreTimeout);

    connect(&m_monitor, &DisplayMonitor::displayChangeStarted,
            this, &GuardianController::onDisplayChangeStarted);
    connect(&m_monitor, &DisplayMonitor::displayTransitionCancelled,
            this, &GuardianController::onDisplayTransitionCancelled);
    connect(&m_monitor, &DisplayMonitor::topologySettled,
            this, &GuardianController::onTopologySettled);
    connect(&m_monitor, &DisplayMonitor::sessionResumedOrUnlocked,
            this, &GuardianController::onSessionResumedOrUnlocked);
    connect(&m_watcher, &DesktopChangeWatcher::desktopChangeSettled,
            this, &GuardianController::onDesktopChangeSettled);
}

void GuardianController::setTopologyProviderForTest(TopologyProvider provider) {
    m_topologyProvider = std::move(provider);
}

void GuardianController::setFullscreenProviderForTest(FullscreenProvider provider) {
    m_fullscreenProvider = std::move(provider);
}

bool GuardianController::isFullscreenBusy() const {
    if (m_fullscreenProvider) {
        return m_fullscreenProvider();
    }
    return DisplayMonitor::isFullscreenOrBusy();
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
    emit profilesUpdated(saved.effectiveId());
    emit userFeedback(QStringLiteral("DeskLock 已锁定当前布局"),
                      QStringLiteral("已锁定当前屏幕默认布局（共 %1 个图标）").arg(saved.icons.size()),
                      false, false);
}

void GuardianController::saveCurrentAsCustomProfile(const QString& alias) {
    m_watcher.pauseForGuard(4000);
    const DisplayTopology topo = currentLiveTopology();
    LayoutProfile saved;
    QString err;
    if (!m_service.saveCurrentAsCustom(topo, alias, saved, err)) {
        emit userFeedback(QStringLiteral("DeskLock 另存失败"),
                          QStringLiteral("另存失败：%1").arg(err), true, false);
        return;
    }
    emit profilesUpdated(saved.effectiveId());
    emit userFeedback(QStringLiteral("DeskLock 已另存自定义布局"),
                      QStringLiteral("已创建独立配置「%1」（共 %2 个图标）")
                          .arg(saved.alias)
                          .arg(saved.icons.size()),
                      false, false);
}

void GuardianController::restoreLayout(const QString& profileIdOrFingerprint) {
    m_watcher.pauseForGuard(8000);
    const DisplayTopology topo = currentLiveTopology();
    const QString targetKey = profileIdOrFingerprint.isEmpty() ? topo.fingerprint : profileIdOrFingerprint;

    const RestoreResult res = m_service.restoreLayout(targetKey, topo);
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

void GuardianController::rollbackSelectedProfile(const QString& profileIdOrFp) {
    if (profileIdOrFp.isEmpty()) {
        return;
    }
    m_watcher.pauseForGuard(8000);
    LayoutProfile rolledBack;
    QString err;
    if (!m_store.rollbackProfileToPrevious(profileIdOrFp, rolledBack, err)) {
        emit userFeedback(QStringLiteral("DeskLock 回退提示"), err, true, false);
        return;
    }
    emit profilesUpdated(rolledBack.effectiveId());

    const DisplayTopology liveTopo = currentLiveTopology();
    if (liveTopo.fingerprint == rolledBack.fingerprint) {
        const RestoreResult res = m_service.restoreLayout(rolledBack.effectiveId(), liveTopo);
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
    if (m_transitionLocked || m_watcher.isGuarded() || isFullscreenBusy()) {
        return;
    }
    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnNewDisplay) {
        return;
    }
    const DisplayTopology topo = currentLiveTopology();
    if (!topo.isValid() || m_store.defaultProfileByFingerprint(topo.fingerprint).has_value()) {
        return;
    }
    LayoutProfile saved;
    QString err;
    if (m_service.tryAutoSaveIfChanged(topo, true, false, saved, err) == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(8000);
        m_settledFingerprint = topo.fingerprint;
        m_settledAtMs = m_stableClock.elapsed();
        emit profilesUpdated(saved.effectiveId());
        const QString msg = QStringLiteral("已为当前屏幕 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(topo.readableLabel)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动保存初始布局"),
                          msg, false, s.showToastNotifications);
    }
}

void GuardianController::onDisplayChangeStarted() {
    // 切屏开始：立刻开启无限期过渡锁并取消任何待保存的新屏初始建档及二次校对，彻底封锁自动保存
    m_transitionLocked = true;
    m_newDisplaySettleTimer.stop();
    m_verifyRestoreTimer.stop();
    m_pendingNewDisplayFp.clear();
    m_watcher.pauseForGuard(20000);
}

void GuardianController::onDisplayTransitionCancelled() {
    // 外设/工作区抖动后屏幕指纹未发生变化，解除过渡锁防止后续正常自动保存被永久锁死
    m_transitionLocked = false;
}

void GuardianController::onTopologySettled(const DisplayTopology& topo) {
    if (!topo.isValid()) {
        m_transitionLocked = false;
        return;
    }
    m_newDisplaySettleTimer.stop();
    m_verifyRestoreTimer.stop();
    m_pendingNewDisplayFp.clear();
    m_settledFingerprint = topo.fingerprint;
    m_settledAtMs = m_stableClock.elapsed();

    const AppSettings s = m_store.settings();
    const bool fullscreenNow = isFullscreenBusy();

    // 第一级：精确匹配该屏幕拓扑的默认配置（最高优先级：立刻恢复旧配置，绝不先存再改！）
    const auto defProf = m_store.defaultProfileByFingerprint(topo.fingerprint);
    if (defProf.has_value()) {
        emit profilesUpdated(defProf->effectiveId());
        if (s.autoRestoreOnDisplayChange) {
            m_watcher.pauseForGuard(15000);
            const RestoreResult res = m_service.restoreLayout(defProf->effectiveId(), topo);
            m_transitionLocked = false;
            m_watcher.pauseForGuard(15000);
            m_settledAtMs = m_stableClock.elapsed();
            if (res.success) {
                emit undoAvailabilityChanged(m_service.canUndoLastRestore());
                m_verifyProfileKey = defProf->effectiveId();
                m_verifyTopo = topo;
                m_verifyRestoreTimer.start(2000);
                if (!fullscreenNow) {
                    const QString msg = QStringLiteral("已切换至 %1，自动归位 %2 个桌面图标")
                                            .arg(topo.readableLabel)
                                            .arg(res.restoredCount);
                    emit userFeedback(QStringLiteral("DeskLock 已自动恢复默认布局"),
                                      msg, false, s.showToastNotifications);
                }
            }
        } else {
            m_transitionLocked = false;
            m_watcher.pauseForGuard(15000);
        }
        return;
    }

    // 第二级：同主屏分辨率 + DPI 兜底匹配（如从“扩展 4K+1080p”切到“仅 4K 单屏”或复制模式复用）
    const auto fallbackProf = m_store.fallbackDefaultByPrimary(
        topo.primaryWidth, topo.primaryHeight, topo.primaryDpi);
    if (fallbackProf.has_value() && s.autoRestoreOnDisplayChange && !fullscreenNow) {
        m_watcher.pauseForGuard(15000);
        const RestoreResult res = m_service.restoreLayout(fallbackProf->effectiveId(), topo);
        m_transitionLocked = false;
        m_watcher.pauseForGuard(15000);
        m_settledAtMs = m_stableClock.elapsed();
        if (res.success) {
            emit undoAvailabilityChanged(m_service.canUndoLastRestore());
            const QString msg = QStringLiteral("已按主屏规格借用「%1」归位 %2 个图标")
                                    .arg(fallbackProf->alias.isEmpty() ? fallbackProf->readableLabel : fallbackProf->alias)
                                    .arg(res.restoredCount);
            emit userFeedback(QStringLiteral("DeskLock 已智能适配布局"),
                              msg, false, s.showToastNotifications);
        }
    } else {
        m_transitionLocked = false;
        m_watcher.pauseForGuard(15000);
    }

    // 第三级：新拓扑 15 秒确认屏幕稳定（且非全屏游戏态）后再为其创建独立默认配置
    emit profilesUpdated(QString());
    if (s.autoSaveOnNewDisplay && !fullscreenNow) {
        m_pendingNewDisplayFp = topo.fingerprint;
        m_pendingNewDisplayTopo = topo;
        m_newDisplaySettleTimer.start(15000);
    }
}

void GuardianController::onNewDisplaySettleTimeout() {
    if (m_transitionLocked || m_pendingNewDisplayFp.isEmpty() || isFullscreenBusy()) {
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
    if (m_store.defaultProfileByFingerprint(liveTopo.fingerprint).has_value()) {
        return;
    }
    LayoutProfile saved;
    QString err;
    if (m_service.tryAutoSaveIfChanged(liveTopo, true, false, saved, err) == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(8000);
        m_settledAtMs = m_stableClock.elapsed();
        emit profilesUpdated(saved.effectiveId());
        const QString msg = QStringLiteral("已为新分辨率 %1 自动创建默认布局（共 %2 个图标）")
                                .arg(liveTopo.readableLabel)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已创建新屏幕默认布局"),
                          msg, false, s.showToastNotifications);
    }
}

void GuardianController::onVerifyRestoreTimeout() {
    if (m_transitionLocked || m_verifyProfileKey.isEmpty()) {
        return;
    }
    const DisplayTopology liveTopo = currentLiveTopology();
    if (!liveTopo.isValid() || liveTopo.fingerprint != m_verifyTopo.fingerprint) {
        return;
    }
    QString err;
    if (m_service.isDesktopDisordered(m_verifyProfileKey, err)) {
        m_watcher.pauseForGuard(10000);
        m_service.restoreLayout(m_verifyProfileKey, liveTopo);
    }
}

void GuardianController::onSessionResumedOrUnlocked() {
    QTimer::singleShot(1200, this, [this]() {
        if (m_transitionLocked || isFullscreenBusy()) {
            return;
        }
        const AppSettings s = m_store.settings();
        if (!s.autoRestoreOnDisplayChange) {
            return;
        }
        const DisplayTopology liveTopo = currentLiveTopology();
        if (!liveTopo.isValid()) {
            return;
        }
        if (liveTopo.fingerprint != m_settledFingerprint) {
            onTopologySettled(liveTopo);
            return;
        }
        const auto defProf = m_store.defaultProfileByFingerprint(liveTopo.fingerprint);
        if (!defProf.has_value()) {
            return;
        }
        QString err;
        if (m_service.isDesktopDisordered(defProf->effectiveId(), err)) {
            m_watcher.pauseForGuard(15000);
            const RestoreResult res = m_service.restoreLayout(defProf->effectiveId(), liveTopo);
            if (res.success && s.showToastNotifications) {
                emit userFeedback(QStringLiteral("DeskLock 唤醒巡检归位"),
                                  QStringLiteral("检测到息屏/锁屏后图标移位，已自动归位 %1 个图标").arg(res.restoredCount),
                                  false, true);
            }
        }
    });
}

void GuardianController::onDesktopChangeSettled() {
    if (m_transitionLocked || m_watcher.isGuarded()) {
        return;
    }

    const DisplayTopology liveTopo = currentLiveTopology();
    if (!liveTopo.isValid()) {
        return;
    }

    // 若实时指纹已变，严禁自动保存，立即转为切屏恢复
    if (liveTopo.fingerprint != m_settledFingerprint) {
        m_transitionLocked = true;
        m_watcher.pauseForGuard(15000);
        onTopologySettled(liveTopo);
        return;
    }

    // 长期稳定使用门槛：切屏后未稳定使用满 30 秒，不自动保存
    if ((m_stableClock.elapsed() - m_settledAtMs) < m_minStableMsForAutoSave) {
        return;
    }

    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnDesktopChange) {
        return;
    }
    if (!m_store.defaultProfileByFingerprint(liveTopo.fingerprint).has_value()) {
        return;
    }

    LayoutProfile saved;
    QString err;
    const AutoSaveOutcome outcome = m_service.tryAutoSaveIfChanged(
        liveTopo, false, true, saved, err);
    if (outcome == AutoSaveOutcome::BlockedByMassChange) {
        // 大面积乱排熔断：严禁覆写默认配置！
        m_watcher.pauseForGuard(10000);
        return;
    }
    if (outcome == AutoSaveOutcome::UpdatedExisting) {
        m_watcher.pauseForGuard(4000);
        emit profilesUpdated(saved.effectiveId());
        const QString msg = QStringLiteral("检测到小幅图标变动，已自动更新默认布局「%1」（共 %2 个图标）")
                                .arg(saved.alias.isEmpty() ? saved.readableLabel : saved.alias)
                                .arg(saved.icons.size());
        emit userFeedback(QStringLiteral("DeskLock 已自动更新默认布局"),
                          msg, false, s.showToastNotifications);
    }
}

}  // namespace desklock
