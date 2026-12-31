#include "SettingsDialog.h"
#include "GlassStyle.h"
#include "core/ConfigStore.h"
#include "core/HotkeyManager.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFocusEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

namespace deskmoor::ui {

namespace {

QString qtKeyToToken(int key) {
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        return QString(QChar('A' + (key - Qt::Key_A)));
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return QString(QChar('0' + (key - Qt::Key_0)));
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        return QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    }
    switch (key) {
    case Qt::Key_Space: return QStringLiteral("Space");
    case Qt::Key_Return:
    case Qt::Key_Enter: return QStringLiteral("Enter");
    case Qt::Key_Tab: return QStringLiteral("Tab");
    case Qt::Key_Backspace: return QStringLiteral("Backspace");
    case Qt::Key_Delete: return QStringLiteral("Delete");
    case Qt::Key_Insert: return QStringLiteral("Insert");
    case Qt::Key_Home: return QStringLiteral("Home");
    case Qt::Key_End: return QStringLiteral("End");
    case Qt::Key_PageUp: return QStringLiteral("PgUp");
    case Qt::Key_PageDown: return QStringLiteral("PgDn");
    case Qt::Key_Up: return QStringLiteral("Up");
    case Qt::Key_Down: return QStringLiteral("Down");
    case Qt::Key_Left: return QStringLiteral("Left");
    case Qt::Key_Right: return QStringLiteral("Right");
    default: return {};
    }
}

}  // namespace

HotkeyRecorderEdit::HotkeyRecorderEdit(const QString& initial, QWidget* parent)
    : QLineEdit(initial, parent)
    , m_committed(initial) {
    setReadOnly(true);
    setAlignment(Qt::AlignCenter);
    setFixedWidth(156);
    setPlaceholderText(QStringLiteral("点击后按组合键"));
}

void HotkeyRecorderEdit::setHotkeyText(const QString& text) {
    m_committed = text;
    setText(text);
    emit hotkeyChanged(m_committed);
}

void HotkeyRecorderEdit::focusInEvent(QFocusEvent* event) {
    m_recording = true;
    setText(QStringLiteral("请按下组合键..."));
    QLineEdit::focusInEvent(event);
}

void HotkeyRecorderEdit::focusOutEvent(QFocusEvent* event) {
    m_recording = false;
    setText(m_committed);
    QLineEdit::focusOutEvent(event);
}

void HotkeyRecorderEdit::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        m_recording = false;
        setText(m_committed);
        clearFocus();
        event->accept();
        return;
    }

    const int key = event->key();
    if (key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Meta) {
        event->accept();
        return;
    }

    const Qt::KeyboardModifiers mods = event->modifiers();
    QStringList parts;
    if (mods & Qt::ControlModifier) parts << QStringLiteral("Ctrl");
    if (mods & Qt::AltModifier) parts << QStringLiteral("Alt");
    if (mods & Qt::ShiftModifier) parts << QStringLiteral("Shift");
    if (mods & Qt::MetaModifier) parts << QStringLiteral("Win");

    const QString keyToken = qtKeyToToken(key);
    if (!parts.isEmpty() && !keyToken.isEmpty()) {
        parts << keyToken;
        m_committed = parts.join(QLatin1Char('+'));
        m_recording = false;
        setText(m_committed);
        clearFocus();
        emit hotkeyChanged(m_committed);
    }
    event->accept();
}

SettingsDialog::SettingsDialog(const deskmoor::AppSettings& currentSettings,
                               bool currentAutostart,
                               QWidget* parent)
    : QDialog(parent)
    , m_savedSettings(currentSettings)
    , m_savedAutostart(currentAutostart)
    , m_draftExportDir(currentSettings.exportDirectory.trimmed()) {
    setWindowTitle(QStringLiteral("DeskMoor 设置与快捷键"));
    setMinimumSize(620, 670);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    // 区块 1：通用守护行为
    auto* genCard = new QFrame(this);
    genCard->setObjectName(QStringLiteral("GlassCard"));
    auto* genLay = new QVBoxLayout(genCard);
    genLay->setContentsMargins(16, 14, 16, 14);
    genLay->setSpacing(10);

    auto* genTitle = new QLabel(QStringLiteral("守护与切屏行为"), genCard);
    genTitle->setObjectName(QStringLiteral("SectionTitle"));
    genLay->addWidget(genTitle);

    m_chkAutoRestore = new QCheckBox(QStringLiteral("切换到已记录的屏幕分辨率时，自动恢复对应布局（不覆盖旧配置）"), genCard);
    m_chkAutoRestore->setChecked(m_savedSettings.autoRestoreOnDisplayChange);
    genLay->addWidget(m_chkAutoRestore);

    m_chkAutoSaveNewDisplay = new QCheckBox(QStringLiteral("切换到未记录的新分辨率稳定 15 秒后，自动保存初始布局并提示"), genCard);
    m_chkAutoSaveNewDisplay->setChecked(m_savedSettings.autoSaveOnNewDisplay);
    genLay->addWidget(m_chkAutoSaveNewDisplay);

    m_chkAutoSaveDesktopChange = new QCheckBox(QStringLiteral("稳定使用 30 秒后小幅图标变动时，自动更新当前屏幕默认布局（大面积乱排自动熔断）"), genCard);
    m_chkAutoSaveDesktopChange->setChecked(m_savedSettings.autoSaveOnDesktopChange);
    genLay->addWidget(m_chkAutoSaveDesktopChange);

    auto* rowDebounce = new QHBoxLayout();
    rowDebounce->addWidget(new QLabel(QStringLiteral("切屏防抖延迟："), genCard));
    m_cmbDebounce = new QComboBox(genCard);
    m_cmbDebounce->addItem(QStringLiteral("0.6 秒（极速推荐）"), 600);
    m_cmbDebounce->addItem(QStringLiteral("1.0 秒（均衡）"), 1000);
    m_cmbDebounce->addItem(QStringLiteral("1.5 秒（稳妥）"), 1500);
    m_cmbDebounce->addItem(QStringLiteral("2.5 秒（慢速接口）"), 2500);
    const int dIdx = m_cmbDebounce->findData(m_savedSettings.debounceMs);
    m_cmbDebounce->setCurrentIndex(dIdx >= 0 ? dIdx : 0);
    rowDebounce->addWidget(m_cmbDebounce);
    rowDebounce->addStretch();
    genLay->addLayout(rowDebounce);

    auto* rowPolicy = new QHBoxLayout();
    rowPolicy->addWidget(new QLabel(QStringLiteral("新增桌面文件处理："), genCard));
    m_cmbNewIcon = new QComboBox(genCard);
    m_cmbNewIcon->addItem(QStringLiteral("自动避让空位（推荐，防止重叠）"), static_cast<int>(deskmoor::NewIconPolicy::AvoidOverlap));
    m_cmbNewIcon->addItem(QStringLiteral("保留其当前位置"), static_cast<int>(deskmoor::NewIconPolicy::KeepCurrent));
    const int pIdx = m_cmbNewIcon->findData(static_cast<int>(m_savedSettings.newIconPolicy));
    m_cmbNewIcon->setCurrentIndex(pIdx >= 0 ? pIdx : 0);
    rowPolicy->addWidget(m_cmbNewIcon);
    rowPolicy->addStretch();
    genLay->addLayout(rowPolicy);

    m_chkCloseToTray = new QCheckBox(QStringLiteral("点击右上角关闭按钮时最小化到系统托盘（保留后台守护）"), genCard);
    m_chkCloseToTray->setChecked(m_savedSettings.closeToTray);
    genLay->addWidget(m_chkCloseToTray);

    m_chkToast = new QCheckBox(QStringLiteral("切屏自动恢复后通过托盘气泡轻提示"), genCard);
    m_chkToast->setChecked(m_savedSettings.showToastNotifications);
    genLay->addWidget(m_chkToast);

    m_chkAutostart = new QCheckBox(QStringLiteral("开机自动启动（以 --autostart 静默驻留托盘，不弹窗打扰）"), genCard);
    m_chkAutostart->setChecked(m_savedAutostart);
    genLay->addWidget(m_chkAutostart);

    auto* rowExportDir = new QHBoxLayout();
    rowExportDir->setSpacing(6);
    rowExportDir->addWidget(new QLabel(QStringLiteral("配置导出专用文件夹："), genCard));
    m_exportDirEdit = new QLineEdit(genCard);
    m_exportDirEdit->setObjectName(QStringLiteral("ExportDirEdit"));
    m_exportDirEdit->setReadOnly(true);
    m_exportDirEdit->setText(deskmoor::ConfigStore::resolveExportDirectory(m_savedSettings));
    auto* btnBrowseDir = new QPushButton(QStringLiteral("更改..."), genCard);
    auto* btnOpenDir = new QPushButton(QStringLiteral("打开"), genCard);
    auto* btnResetDir = new QPushButton(QStringLiteral("默认"), genCard);
    btnBrowseDir->setObjectName(QStringLiteral("ToolBtn"));
    btnOpenDir->setObjectName(QStringLiteral("ToolBtn"));
    btnResetDir->setObjectName(QStringLiteral("ToolBtn"));
    rowExportDir->addWidget(m_exportDirEdit, 1);
    rowExportDir->addWidget(btnBrowseDir);
    rowExportDir->addWidget(btnOpenDir);
    rowExportDir->addWidget(btnResetDir);
    genLay->addLayout(rowExportDir);

    connect(btnBrowseDir, &QPushButton::clicked, this, &SettingsDialog::onBrowseExportDir);
    connect(btnOpenDir, &QPushButton::clicked, this, &SettingsDialog::onOpenExportDir);
    connect(btnResetDir, &QPushButton::clicked, this, &SettingsDialog::onResetExportDir);

    root->addWidget(genCard);

    // 区块 2：全量快捷键自定义
    auto* hkCard = new QFrame(this);
    hkCard->setObjectName(QStringLiteral("GlassCard"));
    auto* hkLay = new QVBoxLayout(hkCard);
    hkLay->setContentsMargins(16, 14, 16, 14);
    hkLay->setSpacing(10);

    auto* hkHeader = new QHBoxLayout();
    auto* hkTitle = new QLabel(QStringLiteral("全局快捷键自定义"), hkCard);
    hkTitle->setObjectName(QStringLiteral("SectionTitle"));
    m_searchEdit = new QLineEdit(hkCard);
    m_searchEdit->setPlaceholderText(QStringLiteral("筛选快捷键功能..."));
    m_searchEdit->setFixedWidth(180);
    auto* resetAllBtn = new QPushButton(QStringLiteral("全部恢复默认"), hkCard);
    hkHeader->addWidget(hkTitle);
    hkHeader->addStretch();
    hkHeader->addWidget(m_searchEdit);
    hkHeader->addWidget(resetAllBtn);
    hkLay->addLayout(hkHeader);

    auto makeHotkeyRow = [&](const QString& label, const QString& currentVal, const QString& defVal,
                             HotkeyRecorderEdit*& outEdit) -> QWidget* {
        auto* row = new QWidget(hkCard);
        auto* hl = new QHBoxLayout(row);
        hl->setContentsMargins(0, 2, 0, 2);
        auto* lbl = new QLabel(label, row);
        outEdit = new HotkeyRecorderEdit(currentVal, row);
        auto* resetBtn = new QPushButton(QStringLiteral("重置"), row);
        resetBtn->setFixedWidth(64);
        connect(resetBtn, &QPushButton::clicked, this, [outEdit, defVal]() {
            outEdit->setHotkeyText(defVal);
        });
        connect(outEdit, &HotkeyRecorderEdit::hotkeyChanged, this, &SettingsDialog::evaluateDirtyState);
        hl->addWidget(lbl, 1);
        hl->addWidget(outEdit);
        hl->addWidget(resetBtn);
        return row;
    };

    const deskmoor::HotkeyBindings defaults;
    m_rowSave = makeHotkeyRow(QStringLiteral("保存当前屏幕布局"), m_savedSettings.hotkeys.saveLayout, defaults.saveLayout, m_hkSave);
    m_rowRestore = makeHotkeyRow(QStringLiteral("立即恢复当前布局"), m_savedSettings.hotkeys.restoreLayout, defaults.restoreLayout, m_hkRestore);
    m_rowToggle = makeHotkeyRow(QStringLiteral("显示 / 隐藏主界面"), m_savedSettings.hotkeys.toggleWindow, defaults.toggleWindow, m_hkToggle);

    hkLay->addWidget(m_rowSave);
    hkLay->addWidget(m_rowRestore);
    hkLay->addWidget(m_rowToggle);

    m_conflictLabel = new QLabel(hkCard);
    m_conflictLabel->setStyleSheet(QStringLiteral("color: #DC2626; font-size: 12px; font-weight: 600;"));
    m_conflictLabel->hide();
    hkLay->addWidget(m_conflictLabel);

    root->addWidget(hkCard);

    // 未生效修改醒目提醒条
    m_pendingBanner = new QFrame(this);
    m_pendingBanner->setObjectName(QStringLiteral("WarnBanner"));
    auto* banLay = new QHBoxLayout(m_pendingBanner);
    banLay->setContentsMargins(12, 8, 12, 8);
    auto* banLbl = new QLabel(QStringLiteral("● 有尚未生效的设置改动，请点击右下角「应用更改」保存并生效"), m_pendingBanner);
    banLbl->setStyleSheet(QStringLiteral("color: #B45309; font-weight: 600; font-size: 12px;"));
    banLay->addWidget(banLbl);
    m_pendingBanner->hide();
    root->addWidget(m_pendingBanner);

    // 底部按钮栏
    auto* btns = new QHBoxLayout();
    auto* cancelBtn = new QPushButton(QStringLiteral("取消 (Esc)"), this);
    m_applyBtn = new QPushButton(QStringLiteral("应用更改"), this);
    m_applyBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    m_applyBtn->setEnabled(false);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_applyBtn, &QPushButton::clicked, this, &SettingsDialog::onApplyClicked);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &SettingsDialog::onSearchTextChanged);
    connect(resetAllBtn, &QPushButton::clicked, this, &SettingsDialog::onResetAllDefaults);

    connect(m_chkAutoRestore, &QCheckBox::toggled, this, &SettingsDialog::evaluateDirtyState);
    connect(m_chkAutoSaveNewDisplay, &QCheckBox::toggled, this, &SettingsDialog::evaluateDirtyState);
    connect(m_chkAutoSaveDesktopChange, &QCheckBox::toggled, this, &SettingsDialog::evaluateDirtyState);
    connect(m_cmbDebounce, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SettingsDialog::evaluateDirtyState);
    connect(m_cmbNewIcon, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SettingsDialog::evaluateDirtyState);
    connect(m_chkCloseToTray, &QCheckBox::toggled, this, &SettingsDialog::evaluateDirtyState);
    connect(m_chkToast, &QCheckBox::toggled, this, &SettingsDialog::evaluateDirtyState);
    connect(m_chkAutostart, &QCheckBox::toggled, this, &SettingsDialog::evaluateDirtyState);

    btns->addStretch();
    btns->addWidget(cancelBtn);
    btns->addWidget(m_applyBtn);
    root->addLayout(btns);

    applyDwmLightRoundedWindow(this);
}

deskmoor::AppSettings SettingsDialog::gatherDraftSettings() const {
    deskmoor::AppSettings s = m_savedSettings;
    s.autoRestoreOnDisplayChange = m_chkAutoRestore->isChecked();
    s.autoSaveOnNewDisplay = m_chkAutoSaveNewDisplay->isChecked();
    s.autoSaveOnDesktopChange = m_chkAutoSaveDesktopChange->isChecked();
    s.debounceMs = m_cmbDebounce->currentData().toInt();
    s.newIconPolicy = static_cast<deskmoor::NewIconPolicy>(m_cmbNewIcon->currentData().toInt());
    s.closeToTray = m_chkCloseToTray->isChecked();
    s.showToastNotifications = m_chkToast->isChecked();
    s.exportDirectory = m_draftExportDir;
    s.hotkeys.saveLayout = m_hkSave->text().trimmed();
    s.hotkeys.restoreLayout = m_hkRestore->text().trimmed();
    s.hotkeys.toggleWindow = m_hkToggle->text().trimmed();
    return s;
}

bool SettingsDialog::hasPendingChanges() const {
    const deskmoor::AppSettings draft = gatherDraftSettings();
    return (draft != m_savedSettings) || (m_chkAutostart->isChecked() != m_savedAutostart);
}

void SettingsDialog::evaluateDirtyState() {
    const deskmoor::AppSettings draft = gatherDraftSettings();
    const QStringList conflicts = deskmoor::HotkeyManager::detectDuplicateConflicts(draft.hotkeys);
    if (!conflicts.isEmpty()) {
        m_conflictLabel->setText(conflicts.join(QLatin1Char('\n')));
        m_conflictLabel->show();
    } else {
        m_conflictLabel->hide();
    }

    const bool dirty = hasPendingChanges();
    m_pendingBanner->setVisible(dirty);
    m_applyBtn->setEnabled(dirty && conflicts.isEmpty());
    m_applyBtn->setText(dirty ? QStringLiteral("应用更改 ●") : QStringLiteral("应用更改"));
    m_applyBtn->setObjectName(dirty ? QStringLiteral("ApplyPendingBtn") : QStringLiteral("PrimaryBtn"));
    m_applyBtn->style()->unpolish(m_applyBtn);
    m_applyBtn->style()->polish(m_applyBtn);
}

void SettingsDialog::onSearchTextChanged(const QString& text) {
    const QString kw = text.trimmed();
    m_rowSave->setVisible(kw.isEmpty() || QStringLiteral("保存当前屏幕布局").contains(kw, Qt::CaseInsensitive));
    m_rowRestore->setVisible(kw.isEmpty() || QStringLiteral("立即恢复当前布局").contains(kw, Qt::CaseInsensitive));
    m_rowToggle->setVisible(kw.isEmpty() || QStringLiteral("显示隐藏主界面").contains(kw, Qt::CaseInsensitive));
}

void SettingsDialog::onResetAllDefaults() {
    const deskmoor::HotkeyBindings defs;
    m_hkSave->setHotkeyText(defs.saveLayout);
    m_hkRestore->setHotkeyText(defs.restoreLayout);
    m_hkToggle->setHotkeyText(defs.toggleWindow);
}

void SettingsDialog::onBrowseExportDir() {
    const QString startDir = m_exportDirEdit->text().trimmed();
    const QString picked = QFileDialog::getExistingDirectory(this, QStringLiteral("选择配置导出专用文件夹"), startDir);
    if (picked.isEmpty()) {
        return;
    }
    m_draftExportDir = QDir::toNativeSeparators(QDir::cleanPath(picked));
    m_exportDirEdit->setText(m_draftExportDir);
    evaluateDirtyState();
}

void SettingsDialog::onOpenExportDir() {
    const QString dirPath = m_exportDirEdit->text().trimmed();
    QString err;
    if (deskmoor::ConfigStore::ensureExportDirectory(dirPath, err)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(dirPath));
    }
}

void SettingsDialog::onResetExportDir() {
    m_draftExportDir.clear();
    m_exportDirEdit->setText(deskmoor::ConfigStore::defaultExportDirectory());
    evaluateDirtyState();
}

void SettingsDialog::onApplyClicked() {
    const deskmoor::AppSettings draft = gatherDraftSettings();
    const bool autostart = m_chkAutostart->isChecked();
    m_savedSettings = draft;
    m_savedAutostart = autostart;
    emit settingsApplied(draft, autostart);
    evaluateDirtyState();
    accept();
}

void SettingsDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        if (m_hkSave->isRecording() || m_hkRestore->isRecording() || m_hkToggle->isRecording()) {
            return;
        }
        reject();
        return;
    }
    QDialog::keyPressEvent(event);
}

}  // namespace deskmoor::ui
