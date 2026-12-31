#include "MainWindow.h"
#include "GlassStyle.h"
#include "OnboardingDialog.h"
#include "SettingsDialog.h"
#include "core/AutostartManager.h"
#include "core/MemoryTrimmer.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QTimer>
#include <QVBoxLayout>

namespace desklock::ui {

MainWindow::MainWindow(desklock::ConfigStore& store,
                       desklock::DesktopService& service,
                       desklock::DisplayMonitor& monitor,
                       desklock::DesktopChangeWatcher& watcher,
                       desklock::HotkeyManager& hotkeys,
                       QWidget* parent)
    : QMainWindow(parent)
    , m_store(store)
    , m_service(service)
    , m_monitor(monitor)
    , m_watcher(watcher)
    , m_hotkeys(hotkeys) {
    setWindowTitle(QStringLiteral("DeskLock v%1 — 多分辨率桌面布局守护").arg(QStringLiteral(DESKLOCK_VERSION)));
    setWindowIcon(createDeskLockIcon(64));
    resize(980, 640);
    setMinimumSize(820, 540);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(12);

    // 顶部状态卡片
    auto* topCard = new QFrame(central);
    topCard->setObjectName(QStringLiteral("GlassCard"));
    auto* topLay = new QHBoxLayout(topCard);
    topLay->setContentsMargins(16, 12, 16, 12);
    topLay->setSpacing(10);

    auto* brandCol = new QVBoxLayout();
    brandCol->setSpacing(2);
    auto* titleLbl = new QLabel(QStringLiteral("DeskLock 桌面布局守护"), topCard);
    titleLbl->setObjectName(QStringLiteral("TitleText"));
    m_topoChip = new QLabel(topCard);
    m_topoChip->setObjectName(QStringLiteral("BadgeChip"));
    brandCol->addWidget(titleLbl);
    brandCol->addWidget(m_topoChip);

    m_iconCountChip = new QLabel(topCard);
    m_iconCountChip->setObjectName(QStringLiteral("MutedText"));

    m_statusChip = new QLabel(topCard);
    m_autoRestoreSwitch = new QCheckBox(QStringLiteral("切屏自动恢复"), topCard);
    m_autoRestoreSwitch->setChecked(m_store.settings().autoRestoreOnDisplayChange);

    auto* btnGuide = new QPushButton(QStringLiteral("使用引导"), topCard);
    auto* btnSettings = new QPushButton(QStringLiteral("设置"), topCard);

    topLay->addLayout(brandCol);
    topLay->addSpacing(8);
    topLay->addWidget(m_iconCountChip);
    topLay->addStretch();
    topLay->addWidget(m_statusChip);
    topLay->addWidget(m_autoRestoreSwitch);
    topLay->addWidget(btnGuide);
    topLay->addWidget(btnSettings);
    root->addWidget(topCard);

    // 自动排列图标冲突提示条
    m_autoArrangeBanner = new QFrame(central);
    m_autoArrangeBanner->setObjectName(QStringLiteral("WarnBanner"));
    auto* warnLay = new QHBoxLayout(m_autoArrangeBanner);
    warnLay->setContentsMargins(14, 8, 14, 8);
    auto* warnText = new QLabel(QStringLiteral("检测到 Windows 开启了「自动排列图标」，这会阻止桌面布局固定。"), m_autoArrangeBanner);
    warnText->setStyleSheet(QStringLiteral("color: #9A3412; font-weight: 600;"));
    auto* btnFixAutoArrange = new QPushButton(QStringLiteral("一键关闭自动排列"), m_autoArrangeBanner);
    btnFixAutoArrange->setObjectName(QStringLiteral("PrimaryBtn"));
    warnLay->addWidget(warnText);
    warnLay->addStretch();
    warnLay->addWidget(btnFixAutoArrange);
    m_autoArrangeBanner->hide();
    root->addWidget(m_autoArrangeBanner);

    // 主体双栏区
    auto* body = new QHBoxLayout();
    body->setSpacing(12);

    // 左侧：布局档列表
    auto* leftCard = new QFrame(central);
    leftCard->setObjectName(QStringLiteral("GlassCard"));
    leftCard->setFixedWidth(290);
    auto* leftLay = new QVBoxLayout(leftCard);
    leftLay->setContentsMargins(14, 14, 14, 14);
    leftLay->setSpacing(10);

    auto* leftHeader = new QHBoxLayout();
    auto* leftTitle = new QLabel(QStringLiteral("已保存屏幕布局"), leftCard);
    leftTitle->setObjectName(QStringLiteral("SectionTitle"));
    auto* btnImport = new QPushButton(QStringLiteral("导入"), leftCard);
    auto* btnExport = new QPushButton(QStringLiteral("导出"), leftCard);
    btnImport->setFixedWidth(54);
    btnExport->setFixedWidth(54);
    leftHeader->addWidget(leftTitle);
    leftHeader->addStretch();
    leftHeader->addWidget(btnImport);
    leftHeader->addWidget(btnExport);
    leftLay->addLayout(leftHeader);

    m_profileList = new QListWidget(leftCard);
    leftLay->addWidget(m_profileList, 1);

    auto* leftFoot = new QHBoxLayout();
    m_btnRename = new QPushButton(QStringLiteral("重命名"), leftCard);
    m_btnDelete = new QPushButton(QStringLiteral("删除"), leftCard);
    m_btnDelete->setObjectName(QStringLiteral("DangerBtn"));
    leftFoot->addWidget(m_btnRename, 1);
    leftFoot->addWidget(m_btnDelete, 1);
    leftLay->addLayout(leftFoot);

    body->addWidget(leftCard);

    // 右侧：微缩画布与核心操作栏
    auto* rightCard = new QFrame(central);
    rightCard->setObjectName(QStringLiteral("GlassCard"));
    auto* rightLay = new QVBoxLayout(rightCard);
    rightLay->setContentsMargins(16, 14, 16, 14);
    rightLay->setSpacing(10);

    auto* rightHeader = new QHBoxLayout();
    auto* metaCol = new QVBoxLayout();
    metaCol->setSpacing(2);
    m_previewTitle = new QLabel(QStringLiteral("布局微缩预览"), rightCard);
    m_previewTitle->setObjectName(QStringLiteral("SectionTitle"));
    m_previewMeta = new QLabel(rightCard);
    m_previewMeta->setObjectName(QStringLiteral("MutedText"));
    metaCol->addWidget(m_previewTitle);
    metaCol->addWidget(m_previewMeta);

    m_btnModeMinimap = new QPushButton(QStringLiteral("微缩图"), rightCard);
    m_btnModeTable = new QPushButton(QStringLiteral("坐标表"), rightCard);
    m_btnModeMinimap->setCheckable(true);
    m_btnModeTable->setCheckable(true);
    m_btnModeMinimap->setChecked(true);

    rightHeader->addLayout(metaCol, 1);
    rightHeader->addWidget(m_btnModeMinimap);
    rightHeader->addWidget(m_btnModeTable);
    rightLay->addLayout(rightHeader);

    m_previewStack = new QStackedWidget(rightCard);
    m_minimap = new LayoutMinimapWidget(rightCard);
    m_iconTable = new QTableWidget(0, 3, rightCard);
    m_iconTable->setHorizontalHeaderLabels({QStringLiteral("图标名称"), QStringLiteral("类型"), QStringLiteral("坐标 (X, Y)")});
    m_iconTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_iconTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_iconTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_iconTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_iconTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_previewStack->addWidget(m_minimap);
    m_previewStack->addWidget(m_iconTable);
    rightLay->addWidget(m_previewStack, 1);

    auto* actionRow = new QHBoxLayout();
    m_btnSave = new QPushButton(QStringLiteral("保存当前布局"), rightCard);
    m_btnSave->setObjectName(QStringLiteral("PrimaryBtn"));
    m_btnRestore = new QPushButton(QStringLiteral("立即恢复此布局"), rightCard);
    m_btnUndo = new QPushButton(QStringLiteral("撤销上次恢复"), rightCard);
    m_btnUndo->setEnabled(false);

    actionRow->addWidget(m_btnSave);
    actionRow->addWidget(m_btnRestore);
    actionRow->addWidget(m_btnUndo);
    actionRow->addStretch();
    rightLay->addLayout(actionRow);

    body->addWidget(rightCard, 1);
    root->addLayout(body, 1);

    setCentralWidget(central);
    m_toast = new ToastOverlay(central);

    // 信号绑定
    connect(&m_monitor, &DisplayMonitor::displayChangeStarted, this, &MainWindow::onDisplayChangeStarted);
    connect(&m_monitor, &DisplayMonitor::topologyChanged, this, &MainWindow::onTopologyChanged);
    connect(&m_monitor, &DisplayMonitor::topologySettled, this, &MainWindow::onTopologySettled);
    connect(&m_watcher, &DesktopChangeWatcher::desktopChangeSettled, this, &MainWindow::onDesktopChangeSettled);

    connect(m_autoRestoreSwitch, &QCheckBox::toggled, this, &MainWindow::onToggleAutoRestore);
    connect(btnSettings, &QPushButton::clicked, this, &MainWindow::onOpenSettings);
    connect(btnGuide, &QPushButton::clicked, this, [this]() { showOnboardingIfNeeded(true); });
    connect(btnFixAutoArrange, &QPushButton::clicked, this, &MainWindow::onDisableAutoArrange);

    connect(m_profileList, &QListWidget::currentRowChanged, this, &MainWindow::onProfileSelectionChanged);
    connect(m_btnRename, &QPushButton::clicked, this, &MainWindow::onRenameSelectedProfile);
    connect(m_btnDelete, &QPushButton::clicked, this, &MainWindow::onDeleteSelectedProfile);
    connect(btnImport, &QPushButton::clicked, this, &MainWindow::onImportProfiles);
    connect(btnExport, &QPushButton::clicked, this, &MainWindow::onExportProfiles);

    connect(m_btnSave, &QPushButton::clicked, this, &MainWindow::onSaveCurrentLayout);
    connect(m_btnRestore, &QPushButton::clicked, this, &MainWindow::onRestoreSelectedOrCurrent);
    connect(m_btnUndo, &QPushButton::clicked, this, &MainWindow::onUndoRestore);
    connect(m_btnModeMinimap, &QPushButton::clicked, this, [this]() { onSwitchPreviewMode(0); });
    connect(m_btnModeTable, &QPushButton::clicked, this, [this]() { onSwitchPreviewMode(1); });

    refreshTopBar();
    refreshProfileList(m_monitor.currentTopology().fingerprint);
    checkAutoArrangeBanner();
    applyDwmLightRoundedWindow(this);
    QTimer::singleShot(2000, this, &MainWindow::onStartupAutoSaveCheck);
}

void MainWindow::showOnboardingIfNeeded(bool force) {
    AppSettings s = m_store.settings();
    if (!force && s.onboardingCompleted) {
        return;
    }
    OnboardingDialog dlg(s.hotkeys, this);
    dlg.exec();
    if (!s.onboardingCompleted) {
        s.onboardingCompleted = true;
        QString err;
        m_store.updateSettings(s, err);
    }
}

void MainWindow::showAndRaise() {
    showNormal();
    raise();
    activateWindow();
    refreshTopBar();
    checkAutoArrangeBanner();
}

void MainWindow::onSaveCurrentLayout() {
    m_watcher.pauseForGuard(4000);
    const DisplayTopology topo = m_monitor.refreshNow();
    LayoutProfile saved;
    QString err;
    if (!m_service.saveCurrentLayout(topo, QString(), saved, err)) {
        m_toast->showMessage(QStringLiteral("保存失败：%1").arg(err), true);
        return;
    }
    refreshTopBar();
    refreshProfileList(saved.fingerprint);
    m_toast->showMessage(QStringLiteral("已锁定当前屏幕布局（共 %1 个图标）").arg(saved.icons.size()));
}

void MainWindow::onRestoreSelectedOrCurrent() {
    m_watcher.pauseForGuard(5000);
    QString targetFp = m_monitor.currentTopology().fingerprint;
    if (auto* item = m_profileList->currentItem()) {
        const QString selectedFp = item->data(Qt::UserRole).toString();
        if (!selectedFp.isEmpty()) {
            targetFp = selectedFp;
        }
    }
    const RestoreResult res = m_service.restoreLayout(targetFp, m_monitor.currentTopology());
    if (!res.success) {
        m_toast->showMessage(QStringLiteral("恢复失败：%1").arg(res.errorMessage), true);
        return;
    }
    m_btnUndo->setEnabled(m_service.canUndoLastRestore());
    m_toast->showMessage(QStringLiteral("已归位 %1 个图标（新增避让 %2 个）")
                             .arg(res.restoredCount)
                             .arg(res.placedNewCount));
}

void MainWindow::onUndoRestore() {
    m_watcher.pauseForGuard(5000);
    const RestoreResult res = m_service.undoLastRestore();
    if (!res.success) {
        m_toast->showMessage(res.errorMessage, true);
        return;
    }
    m_btnUndo->setEnabled(m_service.canUndoLastRestore());
    m_toast->showMessage(QStringLiteral("已撤销恢复，还原 %1 个图标至此前位置").arg(res.restoredCount));
}

void MainWindow::onToggleAutoRestore(bool enabled) {
    AppSettings s = m_store.settings();
    if (s.autoRestoreOnDisplayChange != enabled) {
        s.autoRestoreOnDisplayChange = enabled;
        QString err;
        m_store.updateSettings(s, err);
    }
    m_autoRestoreSwitch->setChecked(enabled);
    refreshTopBar();
    emit autoRestoreChanged(enabled);
}

void MainWindow::onToggleAutostart(bool enabled) {
    QString err;
    if (!AutostartManager::setEnabled(enabled, QCoreApplication::applicationFilePath(), err)) {
        m_toast->showMessage(err, true);
        return;
    }
    emit autostartChanged(enabled);
    m_toast->showMessage(enabled ? QStringLiteral("已开启开机静默自启") : QStringLiteral("已关闭开机自启"));
}

void MainWindow::onQuitRequested() {
    m_quitting = true;
    close();
    QApplication::quit();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!m_quitting && m_store.settings().closeToTray) {
        event->ignore();
        hide();
        scheduleMemoryTrim();
        return;
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (m_toast && m_toast->isVisible()) {
        m_toast->move((centralWidget()->width() - m_toast->width()) / 2,
                      centralWidget()->height() - m_toast->height() - 22);
    }
}

void MainWindow::onDisplayChangeStarted() {
    m_watcher.pauseForGuard(10000);
}

void MainWindow::onTopologyChanged(const desklock::DisplayTopology&) {
    refreshTopBar();
    refreshProfileList();
}

void MainWindow::onTopologySettled(const desklock::DisplayTopology& topo) {
    refreshTopBar();
    refreshProfileList(topo.fingerprint);

    const AppSettings s = m_store.settings();
    if (m_store.profileByFingerprint(topo.fingerprint).has_value()) {
        if (!s.autoRestoreOnDisplayChange) {
            return;
        }
        m_watcher.pauseForGuard(8000);
        const RestoreResult res = m_service.restoreLayout(topo.fingerprint, topo);
        if (res.success) {
            m_btnUndo->setEnabled(m_service.canUndoLastRestore());
            const QString msg = QStringLiteral("已切换至 %1，自动归位 %2 个桌面图标")
                                    .arg(topo.readableLabel)
                                    .arg(res.restoredCount);
            if (isVisible()) {
                m_toast->showMessage(msg);
            }
            if (s.showToastNotifications) {
                emit trayNotifyRequested(QStringLiteral("DeskLock 已自动恢复布局"), msg);
            }
        }
        return;
    }

    if (!s.autoSaveOnNewDisplay) {
        return;
    }
    LayoutProfile saved;
    QString err;
    const AutoSaveOutcome outcome = m_service.tryAutoSaveIfChanged(topo, true, false, saved, err);
    if (outcome == AutoSaveOutcome::SavedNewProfile) {
        m_watcher.pauseForGuard(5000);
        refreshTopBar();
        refreshProfileList(saved.fingerprint);
        const QString msg = QStringLiteral("已为新分辨率 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(topo.readableLabel)
                                .arg(saved.icons.size());
        if (isVisible()) {
            m_toast->showMessage(msg);
        }
        if (s.showToastNotifications) {
            emit trayNotifyRequested(QStringLiteral("DeskLock 已自动保存新屏幕布局"), msg);
        }
    }
}

void MainWindow::onDesktopChangeSettled() {
    if (m_watcher.isGuarded()) {
        return;
    }
    const AppSettings s = m_store.settings();
    if (!s.autoSaveOnDesktopChange) {
        return;
    }
    const DisplayTopology liveTopo = queryCurrentDisplayTopology();
    if (!liveTopo.isValid() || liveTopo.fingerprint != m_monitor.currentTopology().fingerprint) {
        return;
    }

    LayoutProfile saved;
    QString err;
    const AutoSaveOutcome outcome = m_service.tryAutoSaveIfChanged(
        liveTopo, s.autoSaveOnNewDisplay, true, saved, err);
    if (outcome == AutoSaveOutcome::SavedNewProfile || outcome == AutoSaveOutcome::UpdatedExisting) {
        m_watcher.pauseForGuard(3000);
        refreshTopBar();
        refreshProfileList(saved.fingerprint);
        const QString title = (outcome == AutoSaveOutcome::SavedNewProfile)
            ? QStringLiteral("DeskLock 已自动保存新屏幕布局")
            : QStringLiteral("DeskLock 已自动更新当前布局");
        const QString msg = QStringLiteral("检测到桌面图标变动，已自动保存至「%1」（共 %2 个图标）")
                                .arg(saved.alias.isEmpty() ? saved.readableLabel : saved.alias)
                                .arg(saved.icons.size());
        if (isVisible()) {
            m_toast->showMessage(msg);
        }
        if (s.showToastNotifications) {
            emit trayNotifyRequested(title, msg);
        }
    }
}

void MainWindow::onStartupAutoSaveCheck() {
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
        refreshTopBar();
        refreshProfileList(saved.fingerprint);
        const QString msg = QStringLiteral("已为当前屏幕 %1 自动保存初始布局（共 %2 个图标）")
                                .arg(topo.readableLabel)
                                .arg(saved.icons.size());
        if (isVisible()) {
            m_toast->showMessage(msg);
        }
        if (s.showToastNotifications) {
            emit trayNotifyRequested(QStringLiteral("DeskLock 已自动保存初始布局"), msg);
        }
    }
}

void MainWindow::onProfileSelectionChanged() {
    refreshPreviewArea();
}

void MainWindow::onRenameSelectedProfile() {
    auto* item = m_profileList->currentItem();
    if (!item) {
        return;
    }
    const QString fp = item->data(Qt::UserRole).toString();
    const auto prof = m_store.profileByFingerprint(fp);
    if (!prof.has_value()) {
        return;
    }
    bool ok = false;
    const QString alias = QInputDialog::getText(
        this,
        QStringLiteral("重命名布局档"),
        QStringLiteral("输入便于识别的名称（例如“外接 4K 双屏”）："),
        QLineEdit::Normal,
        prof->alias,
        &ok);
    if (!ok || alias.trimmed().isEmpty()) {
        return;
    }
    QString err;
    if (!m_store.renameProfile(fp, alias, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    refreshProfileList(fp);
    m_toast->showMessage(QStringLiteral("已更新布局名称"));
}

void MainWindow::onDeleteSelectedProfile() {
    auto* item = m_profileList->currentItem();
    if (!item) {
        return;
    }
    const QString fp = item->data(Qt::UserRole).toString();
    if (QMessageBox::question(this, QStringLiteral("删除布局档"), QStringLiteral("确定删除所选屏幕布局档吗？")) != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!m_store.removeProfile(fp, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    refreshProfileList();
    m_toast->showMessage(QStringLiteral("已删除布局档"));
}

void MainWindow::onExportProfiles() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出布局配置"), QStringLiteral("desklock-backup.json"), QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    QString err;
    if (!m_store.exportToFile(path, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    m_toast->showMessage(QStringLiteral("布局配置已导出"));
}

void MainWindow::onImportProfiles() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("导入布局配置"), QString(), QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    int count = 0;
    QString err;
    if (!m_store.importFromFile(path, count, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    refreshProfileList();
    m_toast->showMessage(QStringLiteral("已导入 %1 套屏幕布局").arg(count));
}

void MainWindow::onOpenSettings() {
    SettingsDialog dlg(m_store.settings(), AutostartManager::isEnabled(), this);
    connect(&dlg, &SettingsDialog::settingsApplied, this, [this](const AppSettings& newSettings, bool autostartEnabled) {
        QString err;
        if (!m_store.updateSettings(newSettings, err)) {
            m_toast->showMessage(err, true);
            return;
        }
        m_monitor.setDebounceMs(newSettings.debounceMs);
        m_watcher.setDebounceSec(newSettings.autoSaveDebounceSec);
        m_autoRestoreSwitch->setChecked(newSettings.autoRestoreOnDisplayChange);
        emit autoRestoreChanged(newSettings.autoRestoreOnDisplayChange);

        QStringList hkWarn;
        m_hotkeys.applyBindings(newSettings.hotkeys, hkWarn);

        if (AutostartManager::isEnabled() != autostartEnabled) {
            QString asErr;
            AutostartManager::setEnabled(autostartEnabled, QCoreApplication::applicationFilePath(), asErr);
            emit autostartChanged(autostartEnabled);
        }

        refreshTopBar();
        if (!hkWarn.isEmpty()) {
            m_toast->showMessage(hkWarn.first(), true, 3200);
        } else {
            m_toast->showMessage(QStringLiteral("设置与快捷键已应用生效"));
        }
    });
    dlg.exec();
}

void MainWindow::onDisableAutoArrange() {
    QString err;
    if (!m_service.disableAutoArrange(err)) {
        m_toast->showMessage(QStringLiteral("关闭失败：%1").arg(err), true);
        return;
    }
    m_autoArrangeBanner->hide();
    m_toast->showMessage(QStringLiteral("已关闭桌面「自动排列图标」"));
}

void MainWindow::onSwitchPreviewMode(int index) {
    m_previewStack->setCurrentIndex(index);
    m_btnModeMinimap->setChecked(index == 0);
    m_btnModeTable->setChecked(index == 1);
}

void MainWindow::refreshTopBar() {
    const DisplayTopology topo = m_monitor.currentTopology();
    m_topoChip->setText(topo.isValid() ? topo.readableLabel : QStringLiteral("未知显示器"));

    QVector<DesktopIconItem> liveIcons;
    QString backendName;
    QString err;
    if (m_service.listCurrentIcons(liveIcons, backendName, err)) {
        m_iconCountChip->setText(QStringLiteral("桌面图标：%1 个（%2）").arg(liveIcons.size()).arg(backendName));
    } else {
        m_iconCountChip->setText(QStringLiteral("等待桌面就绪"));
    }

    const bool active = m_store.settings().autoRestoreOnDisplayChange;
    m_statusChip->setText(active ? QStringLiteral("● 自动守护中") : QStringLiteral("○ 已暂停自动恢复"));
    m_statusChip->setObjectName(active ? QStringLiteral("StatusOnlineChip") : QStringLiteral("StatusPausedChip"));
    m_statusChip->style()->unpolish(m_statusChip);
    m_statusChip->style()->polish(m_statusChip);
}

void MainWindow::refreshProfileList(const QString& preferFingerprint) {
    const QString currentFp = m_monitor.currentTopology().fingerprint;
    const QString selectedBefore = !preferFingerprint.isEmpty()
        ? preferFingerprint
        : (m_profileList->currentItem() ? m_profileList->currentItem()->data(Qt::UserRole).toString() : currentFp);

    m_profileList->blockSignals(true);
    m_profileList->clear();

    const QVector<LayoutProfile> profiles = m_store.profiles();
    int targetRow = -1;
    for (int i = 0; i < profiles.size(); ++i) {
        const auto& p = profiles[i];
        const bool isLive = (p.fingerprint == currentFp);
        const QString title = p.alias.isEmpty() ? p.readableLabel : p.alias;
        const QString text = QStringLiteral("%1%2\n%3 · %4 个图标")
                                 .arg(isLive ? QStringLiteral("★ [当前屏幕] ") : QString())
                                 .arg(title)
                                 .arg(p.readableLabel)
                                 .arg(p.icons.size());
        auto* item = new QListWidgetItem(text, m_profileList);
        item->setData(Qt::UserRole, p.fingerprint);
        if (p.fingerprint == selectedBefore) {
            targetRow = i;
        }
    }
    if (targetRow >= 0) {
        m_profileList->setCurrentRow(targetRow);
    } else if (m_profileList->count() > 0) {
        m_profileList->setCurrentRow(0);
    }
    m_profileList->blockSignals(false);
    refreshPreviewArea();
}

void MainWindow::refreshPreviewArea() {
    auto* item = m_profileList->currentItem();
    const bool hasSelection = (item != nullptr);
    m_btnRename->setEnabled(hasSelection);
    m_btnDelete->setEnabled(hasSelection);

    if (!hasSelection) {
        m_previewTitle->setText(QStringLiteral("布局微缩预览"));
        m_previewMeta->setText(QStringLiteral("当前还没有保存任何屏幕布局"));
        m_minimap->setProfile(std::nullopt, false);
        m_iconTable->setRowCount(0);
        m_btnRestore->setEnabled(false);
        return;
    }

    const QString fp = item->data(Qt::UserRole).toString();
    const auto prof = m_store.profileByFingerprint(fp);
    if (!prof.has_value()) {
        m_minimap->setProfile(std::nullopt, false);
        m_btnRestore->setEnabled(false);
        return;
    }

    const bool isLive = (fp == m_monitor.currentTopology().fingerprint);
    m_btnRestore->setEnabled(true);
    m_previewTitle->setText(prof->alias.isEmpty() ? prof->readableLabel : prof->alias);
    const QDateTime dt = QDateTime::fromString(prof->savedAtIso, Qt::ISODate);
    m_previewMeta->setText(QStringLiteral("%1 | %2 个图标 | 保存于 %3")
                               .arg(prof->readableLabel)
                               .arg(prof->icons.size())
                               .arg(dt.isValid() ? dt.toString(QStringLiteral("yyyy-MM-dd HH:mm")) : prof->savedAtIso));
    m_minimap->setProfile(prof, isLive);

    m_iconTable->setRowCount(prof->icons.size());
    for (int i = 0; i < prof->icons.size(); ++i) {
        const auto& ic = prof->icons[i];
        m_iconTable->setItem(i, 0, new QTableWidgetItem(ic.displayName));
        m_iconTable->setItem(i, 1, new QTableWidgetItem(ic.isFolder ? QStringLiteral("文件夹") : QStringLiteral("文件/快捷方式")));
        m_iconTable->setItem(i, 2, new QTableWidgetItem(QStringLiteral("(%1, %2)").arg(ic.pos.x()).arg(ic.pos.y())));
    }
}

void MainWindow::checkAutoArrangeBanner() {
    bool enabled = false;
    QString err;
    if (m_service.isAutoArrangeEnabled(enabled, err) && enabled) {
        m_autoArrangeBanner->show();
    } else {
        m_autoArrangeBanner->hide();
    }
}

void MainWindow::scheduleMemoryTrim() {
    QTimer::singleShot(1200, this, [this]() {
        if (!isVisible()) {
            MemoryTrimmer::trimWorkingSet();
        }
    });
}

}  // namespace desklock::ui
