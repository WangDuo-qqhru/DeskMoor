#include "MainWindow.h"
#include "GlassStyle.h"
#include "OnboardingDialog.h"
#include "SettingsDialog.h"
#include "core/AutostartManager.h"

#include <QCloseEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QUrl>
#include <QVBoxLayout>

namespace deskmoor::ui {

namespace {

enum ProfileItemRole {
    RoleProfileId = Qt::UserRole,
    RoleTitle = Qt::UserRole + 1,
    RoleKindTag = Qt::UserRole + 2,
    RoleMetaText = Qt::UserRole + 3,
    RoleIsCustom = Qt::UserRole + 4,
    RoleIsLiveDefault = Qt::UserRole + 5,
    RoleIconCount = Qt::UserRole + 6
};

class ProfileCardDelegate final : public QStyledItemDelegate {
public:
    explicit ProfileCardDelegate(QObject* parent = nullptr)
        : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const int availWidth = qMax(220, (option.rect.width() > 40 ? option.rect.width() : 330) - 28);
        QFont titleFont = option.font;
        titleFont.setPointSizeF(titleFont.pointSizeF() + 0.5);
        titleFont.setWeight(QFont::DemiBold);

        QFont metaFont = option.font;
        metaFont.setPointSizeF(qMax(8.0, metaFont.pointSizeF() - 0.5));

        const QString title = index.data(RoleTitle).toString();
        const QString meta = index.data(RoleMetaText).toString();

        const QFontMetrics tfm(titleFont);
        const QFontMetrics mfm(metaFont);
        const int titleH = tfm.boundingRect(QRect(0, 0, availWidth - 8, 1000), Qt::TextWordWrap, title).height();
        const int badgeH = 22;
        const int metaH = mfm.boundingRect(QRect(0, 0, availWidth - 8, 1000), Qt::TextWordWrap, meta).height();

        const int totalH = 10 + titleH + 6 + badgeH + 5 + metaH + 12;
        return QSize(availWidth, qMax(82, totalH));
    }

    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const QRectF cardRect = QRectF(option.rect).adjusted(4, 3, -4, -3);
        const bool selected = (option.state & QStyle::State_Selected);
        const bool hovered = (option.state & QStyle::State_MouseOver);

        QColor bg = selected ? QColor(232, 241, 255) : (hovered ? QColor(246, 250, 255) : QColor(255, 255, 255, 240));
        QColor border = selected ? QColor(147, 197, 253) : (hovered ? QColor(203, 217, 236) : QColor(226, 234, 246));
        painter->setBrush(bg);
        painter->setPen(QPen(border, 1.0));
        painter->drawRoundedRect(cardRect, 10, 10);

        if (selected) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(37, 99, 235));
            painter->drawRoundedRect(QRectF(cardRect.left() + 1, cardRect.top() + 8, 3.5, cardRect.height() - 16), 2, 2);
        }

        const qreal leftPad = cardRect.left() + 12;
        const qreal rightPad = cardRect.right() - 10;
        const qreal textW = qMax(80.0, rightPad - leftPad);
        qreal y = cardRect.top() + 9;

        QFont titleFont = option.font;
        titleFont.setPointSizeF(titleFont.pointSizeF() + 0.5);
        titleFont.setWeight(QFont::DemiBold);
        painter->setFont(titleFont);
        painter->setPen(selected ? QColor(30, 58, 138) : QColor(15, 23, 42));

        const QString title = index.data(RoleTitle).toString();
        const QRectF titleBox(leftPad, y, textW, 200);
        QRectF titleUsed;
        painter->drawText(titleBox, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, title, &titleUsed);
        y += titleUsed.height() + 6;

        // 类型胶囊 + 图标数量胶囊
        const bool isCustom = index.data(RoleIsCustom).toBool();
        const bool isLive = index.data(RoleIsLiveDefault).toBool();
        const QString kindTag = index.data(RoleKindTag).toString();
        const int iconCount = index.data(RoleIconCount).toInt();

        QFont badgeFont = option.font;
        badgeFont.setPointSizeF(qMax(7.8, badgeFont.pointSizeF() - 1.0));
        badgeFont.setWeight(QFont::DemiBold);
        painter->setFont(badgeFont);
        const QFontMetrics bfm(badgeFont);

        QColor pillBg = isCustom ? QColor(245, 243, 255) : (isLive ? QColor(236, 253, 245) : QColor(241, 245, 249));
        QColor pillBorder = isCustom ? QColor(221, 214, 254) : (isLive ? QColor(167, 243, 208) : QColor(203, 213, 225));
        QColor pillText = isCustom ? QColor(109, 40, 217) : (isLive ? QColor(4, 120, 87) : QColor(71, 85, 105));

        const int pillW = bfm.horizontalAdvance(kindTag) + 14;
        const QRectF pillRect(leftPad, y, pillW, 20);
        painter->setBrush(pillBg);
        painter->setPen(QPen(pillBorder, 1.0));
        painter->drawRoundedRect(pillRect, 6, 6);
        painter->setPen(pillText);
        painter->drawText(pillRect, Qt::AlignCenter, kindTag);

        const QString countText = QStringLiteral("%1 个图标").arg(iconCount);
        const int countW = bfm.horizontalAdvance(countText) + 12;
        const QRectF countRect(pillRect.right() + 6, y, countW, 20);
        painter->setBrush(QColor(248, 250, 252));
        painter->setPen(QPen(QColor(226, 232, 240), 1.0));
        painter->drawRoundedRect(countRect, 6, 6);
        painter->setPen(QColor(71, 85, 105));
        painter->drawText(countRect, Qt::AlignCenter, countText);

        y += 24;

        QFont metaFont = option.font;
        metaFont.setPointSizeF(qMax(8.0, metaFont.pointSizeF() - 0.5));
        painter->setFont(metaFont);
        painter->setPen(QColor(100, 116, 139));
        const QString meta = index.data(RoleMetaText).toString();
        painter->drawText(QRectF(leftPad, y, textW, cardRect.bottom() - y - 4),
                          Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                          meta);

        painter->restore();
    }
};

}  // namespace

MainWindow::MainWindow(deskmoor::ConfigStore& store,
                       deskmoor::DesktopService& service,
                       deskmoor::DisplayMonitor& monitor,
                       deskmoor::GuardianController& guardian,
                       QWidget* parent)
    : QMainWindow(parent)
    , m_store(store)
    , m_service(service)
    , m_monitor(monitor)
    , m_guardian(guardian) {
    setWindowTitle(QStringLiteral("DeskMoor v%1 — 多分辨率桌面布局守护").arg(QStringLiteral(DESKMOOR_VERSION)));
    setWindowIcon(createDeskMoorIcon(64));
    resize(1100, 680);
    setMinimumSize(920, 580);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(12);

    auto* topCard = new QFrame(central);
    topCard->setObjectName(QStringLiteral("GlassCard"));
    auto* topLay = new QHBoxLayout(topCard);
    topLay->setContentsMargins(16, 12, 16, 12);
    topLay->setSpacing(10);

    auto* brandIcon = new QLabel(topCard);
    brandIcon->setPixmap(createDeskMoorIcon(64).pixmap(36, 36));
    brandIcon->setFixedSize(36, 36);

    auto* brandCol = new QVBoxLayout();
    brandCol->setSpacing(5);
    auto* titleRow = new QHBoxLayout();
    titleRow->setSpacing(8);
    auto* titleLbl = new QLabel(QStringLiteral("DeskMoor 桌面布局守护"), topCard);
    titleLbl->setObjectName(QStringLiteral("TitleText"));
    auto* verChip = new QLabel(QStringLiteral("v%1").arg(QStringLiteral(DESKMOOR_VERSION)), topCard);
    verChip->setObjectName(QStringLiteral("VersionChip"));
    titleRow->addWidget(titleLbl);
    titleRow->addWidget(verChip);
    titleRow->addStretch();

    m_topoChip = new QLabel(topCard);
    m_topoChip->setObjectName(QStringLiteral("BadgeChip"));
    brandCol->addLayout(titleRow);
    brandCol->addWidget(m_topoChip);

    m_iconCountChip = new QLabel(topCard);
    m_iconCountChip->setObjectName(QStringLiteral("IconCountChip"));

    m_statusChip = new QLabel(topCard);
    m_autoRestoreSwitch = new QCheckBox(QStringLiteral("切屏自动恢复"), topCard);
    m_autoRestoreSwitch->setChecked(m_store.settings().autoRestoreOnDisplayChange);

    auto* btnGuide = new QPushButton(QStringLiteral("使用引导"), topCard);
    auto* btnSettings = new QPushButton(QStringLiteral("设置"), topCard);

    topLay->addWidget(brandIcon, 0, Qt::AlignVCenter);
    topLay->addLayout(brandCol);
    topLay->addSpacing(6);
    topLay->addWidget(m_iconCountChip, 0, Qt::AlignVCenter);
    topLay->addStretch();
    topLay->addWidget(m_statusChip, 0, Qt::AlignVCenter);
    topLay->addWidget(m_autoRestoreSwitch, 0, Qt::AlignVCenter);
    topLay->addWidget(btnGuide, 0, Qt::AlignVCenter);
    topLay->addWidget(btnSettings, 0, Qt::AlignVCenter);
    root->addWidget(topCard);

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

    auto* body = new QHBoxLayout();
    body->setSpacing(12);

    auto* leftCard = new QFrame(central);
    leftCard->setObjectName(QStringLiteral("GlassCard"));
    leftCard->setFixedWidth(376);
    auto* leftLay = new QVBoxLayout(leftCard);
    leftLay->setContentsMargins(14, 14, 14, 14);
    leftLay->setSpacing(10);

    auto* leftHeader = new QHBoxLayout();
    auto* leftTitle = new QLabel(QStringLiteral("屏幕与自定义布局"), leftCard);
    leftTitle->setObjectName(QStringLiteral("SectionTitle"));
    m_profileCountBadge = new QLabel(QStringLiteral("0 套"), leftCard);
    m_profileCountBadge->setObjectName(QStringLiteral("CountBadge"));
    leftHeader->addWidget(leftTitle);
    leftHeader->addStretch();
    leftHeader->addWidget(m_profileCountBadge);
    leftLay->addLayout(leftHeader);

    auto* leftTools = new QHBoxLayout();
    leftTools->setSpacing(8);
    m_btnSaveCustom = new QPushButton(QStringLiteral("另存为"), leftCard);
    m_btnSaveCustom->setObjectName(QStringLiteral("ToolBtn"));
    m_btnSaveCustom->setToolTip(QStringLiteral("将当前桌面另存为一份独立的自定义布局，不与默认配置重合"));
    m_btnImport = new QPushButton(QStringLiteral("导入"), leftCard);
    m_btnImport->setObjectName(QStringLiteral("ToolBtn"));
    m_btnImport->setToolTip(QStringLiteral("从导出文件夹或指定 JSON 文件导入布局配置"));
    m_btnExport = new QPushButton(QStringLiteral("导出 ▾"), leftCard);
    m_btnExport->setObjectName(QStringLiteral("ToolBtn"));
    m_btnExport->setToolTip(QStringLiteral("按当前分辨率自动命名并导出到专用导出文件夹"));

    auto* exportMenu = new QMenu(m_btnExport);
    m_actExportSelected = exportMenu->addAction(QStringLiteral("导出当前选中布局（按分辨率命名）"));
    auto* actExportAll = exportMenu->addAction(QStringLiteral("导出全部布局备份"));
    exportMenu->addSeparator();
    auto* actOpenExports = exportMenu->addAction(QStringLiteral("打开导出文件夹"));
    m_btnExport->setMenu(exportMenu);

    leftTools->addWidget(m_btnSaveCustom, 1);
    leftTools->addWidget(m_btnImport, 1);
    leftTools->addWidget(m_btnExport, 1);
    leftLay->addLayout(leftTools);

    m_profileList = new QListWidget(leftCard);
    m_profileList->setItemDelegate(new ProfileCardDelegate(m_profileList));
    m_profileList->setTextElideMode(Qt::ElideNone);
    m_profileList->setWordWrap(true);
    m_profileList->setUniformItemSizes(false);
    m_profileList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_profileList->setSpacing(2);
    leftLay->addWidget(m_profileList, 1);

    auto* leftFoot = new QHBoxLayout();
    leftFoot->setSpacing(8);
    m_btnRename = new QPushButton(QStringLiteral("重命名"), leftCard);
    m_btnDelete = new QPushButton(QStringLiteral("删除"), leftCard);
    m_btnDelete->setObjectName(QStringLiteral("DangerBtn"));
    leftFoot->addWidget(m_btnRename, 1);
    leftFoot->addWidget(m_btnDelete, 1);
    leftLay->addLayout(leftFoot);

    body->addWidget(leftCard);

    auto* rightCard = new QFrame(central);
    rightCard->setObjectName(QStringLiteral("GlassCard"));
    auto* rightLay = new QVBoxLayout(rightCard);
    rightLay->setContentsMargins(16, 14, 16, 14);
    rightLay->setSpacing(10);

    auto* rightHeader = new QHBoxLayout();
    auto* metaCol = new QVBoxLayout();
    metaCol->setSpacing(3);
    m_previewTitle = new QLabel(QStringLiteral("布局微缩预览"), rightCard);
    m_previewTitle->setObjectName(QStringLiteral("SectionTitle"));
    m_previewMeta = new QLabel(rightCard);
    m_previewMeta->setObjectName(QStringLiteral("MutedText"));
    metaCol->addWidget(m_previewTitle);
    metaCol->addWidget(m_previewMeta);

    auto* segBox = new QFrame(rightCard);
    segBox->setObjectName(QStringLiteral("SegmentGroup"));
    auto* segLay = new QHBoxLayout(segBox);
    segLay->setContentsMargins(3, 3, 3, 3);
    segLay->setSpacing(3);
    m_btnModeMinimap = new QPushButton(QStringLiteral("微缩图"), segBox);
    m_btnModeMinimap->setObjectName(QStringLiteral("SegBtn"));
    m_btnModeTable = new QPushButton(QStringLiteral("坐标表"), segBox);
    m_btnModeTable->setObjectName(QStringLiteral("SegBtn"));
    m_btnModeMinimap->setCheckable(true);
    m_btnModeTable->setCheckable(true);
    m_btnModeMinimap->setChecked(true);
    segLay->addWidget(m_btnModeMinimap);
    segLay->addWidget(m_btnModeTable);

    rightHeader->addLayout(metaCol, 1);
    rightHeader->addWidget(segBox, 0, Qt::AlignVCenter);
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
    actionRow->setSpacing(8);
    m_btnSave = new QPushButton(QStringLiteral("保存当前布局"), rightCard);
    m_btnSave->setObjectName(QStringLiteral("PrimaryBtn"));
    m_btnRestore = new QPushButton(QStringLiteral("立即恢复此布局"), rightCard);
    m_btnRestore->setObjectName(QStringLiteral("SecondaryPrimaryBtn"));
    m_btnUndo = new QPushButton(QStringLiteral("撤销上次恢复"), rightCard);
    m_btnUndo->setEnabled(m_service.canUndoLastRestore());
    m_btnRollbackSaved = new QPushButton(QStringLiteral("回退上一版保存"), rightCard);
    m_btnRollbackSaved->setToolTip(QStringLiteral("若当前布局被意外覆盖，点击可一键还原到上一次保存的版本"));
    m_btnRollbackSaved->setEnabled(false);

    actionRow->addWidget(m_btnSave);
    actionRow->addWidget(m_btnRestore);
    actionRow->addStretch();
    actionRow->addWidget(m_btnUndo);
    actionRow->addWidget(m_btnRollbackSaved);
    rightLay->addLayout(actionRow);

    body->addWidget(rightCard, 1);
    root->addLayout(body, 1);

    setCentralWidget(central);
    m_toast = new ToastOverlay(central);

    connect(&m_monitor, &DisplayMonitor::topologyChanged, this, &MainWindow::onTopologyChanged);
    connect(&m_guardian, &GuardianController::profilesUpdated, this, &MainWindow::onProfilesUpdated);
    connect(&m_guardian, &GuardianController::undoAvailabilityChanged, m_btnUndo, &QPushButton::setEnabled);
    connect(&m_guardian, &GuardianController::autoRestoreChanged, this, [this](bool enabled) {
        m_autoRestoreSwitch->blockSignals(true);
        m_autoRestoreSwitch->setChecked(enabled);
        m_autoRestoreSwitch->blockSignals(false);
        refreshTopBar();
    });
    connect(&m_guardian, &GuardianController::settingsUpdated, this, [this]() {
        refreshTopBar();
    });
    connect(&m_guardian, &GuardianController::userFeedback, this,
            [this](const QString&, const QString& message, bool isWarning, bool) {
                if (isVisible()) {
                    m_toast->showMessage(message, isWarning);
                }
            });

    connect(m_autoRestoreSwitch, &QCheckBox::toggled, &m_guardian, &GuardianController::setAutoRestoreEnabled);
    connect(btnSettings, &QPushButton::clicked, this, &MainWindow::onOpenSettings);
    connect(btnGuide, &QPushButton::clicked, this, [this]() { showOnboardingIfNeeded(true); });
    connect(btnFixAutoArrange, &QPushButton::clicked, this, &MainWindow::onDisableAutoArrange);

    connect(m_profileList, &QListWidget::currentRowChanged, this, &MainWindow::onProfileSelectionChanged);
    connect(m_btnRename, &QPushButton::clicked, this, &MainWindow::onRenameSelectedProfile);
    connect(m_btnDelete, &QPushButton::clicked, this, &MainWindow::onDeleteSelectedProfile);
    connect(m_btnSaveCustom, &QPushButton::clicked, this, &MainWindow::onSaveAsCustomProfile);
    connect(m_btnImport, &QPushButton::clicked, this, &MainWindow::onImportProfiles);
    connect(m_actExportSelected, &QAction::triggered, this, &MainWindow::onExportSelectedProfile);
    connect(actExportAll, &QAction::triggered, this, &MainWindow::onExportAllProfiles);
    connect(actOpenExports, &QAction::triggered, this, &MainWindow::onOpenExportDirectory);

    connect(m_btnSave, &QPushButton::clicked, &m_guardian, &GuardianController::saveCurrentLayout);
    connect(m_btnRestore, &QPushButton::clicked, this, &MainWindow::onRestoreClicked);
    connect(m_btnUndo, &QPushButton::clicked, &m_guardian, &GuardianController::undoLastRestore);
    connect(m_btnRollbackSaved, &QPushButton::clicked, this, &MainWindow::onRollbackSavedClicked);
    connect(m_btnModeMinimap, &QPushButton::clicked, this, [this]() { onSwitchPreviewMode(0); });
    connect(m_btnModeTable, &QPushButton::clicked, this, [this]() { onSwitchPreviewMode(1); });

    refreshTopBar();
    refreshProfileList(m_monitor.currentTopology().fingerprint);
    checkAutoArrangeBanner();
    applyDwmLightRoundedWindow(this);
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

void MainWindow::prepareToQuit() {
    m_quitting = true;
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!m_quitting && m_store.settings().closeToTray) {
        event->ignore();
        hide();
        emit hiddenToTray();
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

void MainWindow::onRestoreClicked() {
    QString targetFp;
    if (auto* item = m_profileList->currentItem()) {
        targetFp = item->data(Qt::UserRole).toString();
    }
    m_guardian.restoreLayout(targetFp);
}

void MainWindow::onRollbackSavedClicked() {
    QString targetFp;
    if (auto* item = m_profileList->currentItem()) {
        targetFp = item->data(Qt::UserRole).toString();
    }
    if (!targetFp.isEmpty()) {
        m_guardian.rollbackSelectedProfile(targetFp);
    }
}

void MainWindow::onProfilesUpdated(const QString& focusFingerprint) {
    refreshTopBar();
    refreshProfileList(focusFingerprint);
}

void MainWindow::onTopologyChanged(const deskmoor::DisplayTopology&) {
    refreshTopBar();
    refreshProfileList();
}

void MainWindow::onProfileSelectionChanged() {
    refreshPreviewArea();
}

void MainWindow::onRenameSelectedProfile() {
    auto* item = m_profileList->currentItem();
    if (!item) {
        return;
    }
    const QString pid = item->data(Qt::UserRole).toString();
    const auto prof = m_store.profileById(pid);
    if (!prof.has_value()) {
        return;
    }
    bool ok = false;
    const QString alias = QInputDialog::getText(
        this,
        QStringLiteral("重命名布局档"),
        QStringLiteral("输入便于识别的名称（完整显示无省略号）："),
        QLineEdit::Normal,
        prof->alias,
        &ok);
    if (!ok || alias.trimmed().isEmpty()) {
        return;
    }
    QString err;
    if (!m_store.renameProfile(pid, alias, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    refreshProfileList(pid);
    m_toast->showMessage(QStringLiteral("已更新布局名称"));
}

void MainWindow::onDeleteSelectedProfile() {
    auto* item = m_profileList->currentItem();
    if (!item) {
        return;
    }
    const QString pid = item->data(Qt::UserRole).toString();
    if (QMessageBox::question(this, QStringLiteral("删除布局档"), QStringLiteral("确定删除所选屏幕布局档吗？")) != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!m_store.removeProfile(pid, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    refreshProfileList();
    m_toast->showMessage(QStringLiteral("已删除布局档"));
}

void MainWindow::onSaveAsCustomProfile() {
    bool ok = false;
    const QString alias = QInputDialog::getText(
        this,
        QStringLiteral("另存为独立自定义布局"),
        QStringLiteral("输入自定义配置名称（不与默认配置重合，可自由切换）："),
        QLineEdit::Normal,
        QString(),
        &ok);
    if (!ok || alias.trimmed().isEmpty()) {
        return;
    }
    m_guardian.saveCurrentAsCustomProfile(alias.trimmed());
}

void MainWindow::onExportSelectedProfile() {
    auto* item = m_profileList->currentItem();
    if (!item) {
        onExportAllProfiles();
        return;
    }
    const QString pid = item->data(RoleProfileId).toString();
    const auto prof = m_store.profileById(pid);
    if (!prof.has_value()) {
        m_toast->showMessage(QStringLiteral("未找到选中的布局配置"), true);
        return;
    }

    const QString exportDir = ConfigStore::resolveExportDirectory(m_store.settings());
    QString err;
    ConfigStore::ensureExportDirectory(exportDir, err);
    const QString defaultFile = QDir(exportDir).filePath(ConfigStore::buildResolutionExportFileName(*prof));
    const QString path = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("导出选中布局配置"),
        defaultFile,
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    if (!m_store.exportProfileToFile(pid, path, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    m_toast->showMessage(QStringLiteral("已导出至：%1").arg(QFileInfo(path).fileName()));
}

void MainWindow::onExportAllProfiles() {
    const QString exportDir = ConfigStore::resolveExportDirectory(m_store.settings());
    QString err;
    ConfigStore::ensureExportDirectory(exportDir, err);
    const QString defaultFile = QDir(exportDir).filePath(
        ConfigStore::buildAllProfilesExportFileName(m_monitor.currentTopology()));
    const QString path = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("导出全部布局配置"),
        defaultFile,
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    if (!m_store.exportToFile(path, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    m_toast->showMessage(QStringLiteral("全部布局已导出至：%1").arg(QFileInfo(path).fileName()));
}

void MainWindow::onOpenExportDirectory() {
    const QString exportDir = ConfigStore::resolveExportDirectory(m_store.settings());
    QString err;
    if (!ConfigStore::ensureExportDirectory(exportDir, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(exportDir));
}

void MainWindow::onImportProfiles() {
    const QString exportDir = ConfigStore::resolveExportDirectory(m_store.settings());
    QString err;
    ConfigStore::ensureExportDirectory(exportDir, err);
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("导入布局配置"),
        exportDir,
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    int count = 0;
    if (!m_store.importFromFile(path, count, err)) {
        m_toast->showMessage(err, true);
        return;
    }
    refreshProfileList();
    m_toast->showMessage(QStringLiteral("已导入 %1 套屏幕布局").arg(count));
}

void MainWindow::onOpenSettings() {
    SettingsDialog dlg(m_store.settings(), AutostartManager::isEnabled(), this);
    connect(&dlg, &SettingsDialog::settingsApplied, &m_guardian, &GuardianController::applySettings);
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
        m_iconCountChip->setText(QStringLiteral("桌面图标 %1 个").arg(liveIcons.size()));
        m_iconCountChip->setToolTip(QStringLiteral("当前桌面引擎：%1").arg(backendName));
    } else {
        m_iconCountChip->setText(QStringLiteral("等待桌面就绪"));
        m_iconCountChip->setToolTip(QString());
    }

    const bool active = m_store.settings().autoRestoreOnDisplayChange;
    m_statusChip->setText(active ? QStringLiteral("● 自动守护中") : QStringLiteral("○ 已暂停自动恢复"));
    m_statusChip->setObjectName(active ? QStringLiteral("StatusOnlineChip") : QStringLiteral("StatusPausedChip"));
    m_statusChip->style()->unpolish(m_statusChip);
    m_statusChip->style()->polish(m_statusChip);
}

void MainWindow::refreshProfileList(const QString& preferProfileId) {
    const QString currentFp = m_monitor.currentTopology().fingerprint;
    const QString defaultCurrentId = QStringLiteral("default::") + currentFp;
    const QString selectedBefore = !preferProfileId.isEmpty()
        ? preferProfileId
        : (m_profileList->currentItem() ? m_profileList->currentItem()->data(Qt::UserRole).toString() : defaultCurrentId);

    m_profileList->blockSignals(true);
    m_profileList->clear();

    const QVector<LayoutProfile> profiles = m_store.profiles();
    if (m_profileCountBadge) {
        m_profileCountBadge->setText(QStringLiteral("%1 套").arg(profiles.size()));
    }
    int targetRow = -1;
    for (int i = 0; i < profiles.size(); ++i) {
        const auto& p = profiles[i];
        const QString pid = p.effectiveId();
        const bool isLiveDefault = (!p.isCustom && p.fingerprint == currentFp);
        const QString title = p.alias.isEmpty() ? p.readableLabel : p.alias;
        const QString kindTag = p.isCustom
            ? QStringLiteral("◆ 自定义/导入")
            : (isLiveDefault ? QStringLiteral("★ 当前屏幕默认") : QStringLiteral("● 屏幕默认"));
        auto* item = new QListWidgetItem(m_profileList);
        item->setData(RoleProfileId, pid);
        item->setData(RoleTitle, title);
        item->setData(RoleKindTag, kindTag);
        item->setData(RoleMetaText, p.readableLabel);
        item->setData(RoleIsCustom, p.isCustom);
        item->setData(RoleIsLiveDefault, isLiveDefault);
        item->setData(RoleIconCount, p.icons.size());
        if (pid == selectedBefore) {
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
    if (m_actExportSelected) {
        m_actExportSelected->setEnabled(hasSelection);
    }

    if (!hasSelection) {
        m_previewTitle->setText(QStringLiteral("布局微缩预览"));
        m_previewMeta->setText(QStringLiteral("当前还没有保存任何屏幕布局"));
        m_minimap->setProfile(std::nullopt, false);
        m_iconTable->setRowCount(0);
        m_btnRestore->setEnabled(false);
        m_btnRollbackSaved->setEnabled(false);
        return;
    }

    const QString pid = item->data(Qt::UserRole).toString();
    const auto prof = m_store.profileById(pid);
    if (!prof.has_value()) {
        m_minimap->setProfile(std::nullopt, false);
        m_btnRestore->setEnabled(false);
        m_btnRollbackSaved->setEnabled(false);
        return;
    }

    const bool isLive = (prof->fingerprint == m_monitor.currentTopology().fingerprint);
    m_btnRestore->setEnabled(true);
    m_btnRollbackSaved->setEnabled(prof->hasPreviousBackup());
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

}  // namespace deskmoor::ui
