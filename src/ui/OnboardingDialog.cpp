#include "OnboardingDialog.h"
#include "GlassStyle.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QVBoxLayout>

namespace desklock::ui {

namespace {

QWidget* makeStepPage(const QString& badge, const QString& title, const QString& body, const QString& tip) {
    auto* page = new QWidget();
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(6, 6, 6, 6);
    v->setSpacing(12);

    auto* badgeLbl = new QLabel(badge, page);
    badgeLbl->setObjectName(QStringLiteral("BadgeChip"));
    badgeLbl->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    auto* titleLbl = new QLabel(title, page);
    titleLbl->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: 700; color: #0F172A;"));
    titleLbl->setWordWrap(true);

    auto* bodyLbl = new QLabel(body, page);
    bodyLbl->setStyleSheet(QStringLiteral("font-size: 13px; color: #334155; line-height: 1.5;"));
    bodyLbl->setWordWrap(true);

    auto* tipCard = new QFrame(page);
    tipCard->setObjectName(QStringLiteral("SubtleCard"));
    auto* tipLay = new QVBoxLayout(tipCard);
    tipLay->setContentsMargins(14, 12, 14, 12);
    auto* tipLbl = new QLabel(tip, tipCard);
    tipLbl->setStyleSheet(QStringLiteral("font-size: 12.5px; color: #1E40AF;"));
    tipLbl->setWordWrap(true);
    tipLay->addWidget(tipLbl);

    v->addWidget(badgeLbl);
    v->addWidget(titleLbl);
    v->addWidget(bodyLbl);
    v->addWidget(tipCard);
    v->addStretch();
    return page;
}

}  // namespace

OnboardingDialog::OnboardingDialog(const desklock::HotkeyBindings& hotkeys, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(QStringLiteral("欢迎使用 DeskLock"));
    setFixedSize(560, 390);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(14);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("GlassCard"));
    auto* cardLay = new QVBoxLayout(card);
    cardLay->setContentsMargins(20, 18, 20, 18);
    cardLay->setSpacing(12);

    m_stack = new QStackedWidget(card);
    m_stack->addWidget(makeStepPage(
        QStringLiteral("第 1 步 / 共 3 步 · 多屏指纹锁定"),
        QStringLiteral("不同分辨率与缩放，各存各的完美布局"),
        QStringLiteral("DeskLock 会同时识别每块显示器的物理分辨率、DPI 缩放和主副屏拓扑。"
                       "无论是 4K@150% 外接双屏，还是拔线后的 1080p 笔记本单屏，都会分别独立保存，互不干扰。"),
        QStringLiteral("建议：先在当前显示器环境下排好桌面文件夹，点击一次「保存当前布局」；切换屏幕后再排好保存一次即可。")));

    m_stack->addWidget(makeStepPage(
        QStringLiteral("第 2 步 / 共 3 步 · 切屏防抖只读恢复"),
        QStringLiteral("只恢复、不覆盖，新增文件自动找空位"),
        QStringLiteral("插拔显示器或合盖切换时，DeskLock 会在 1.5 秒防抖后自动套用对应布局。"
                       "恢复过程只读不写，绝不会把 Windows 挤乱的坐标反向覆盖到你的配置里；每次恢复前还会保留内存快照，可一键撤销。"),
        QStringLiteral("提示：如果系统开启了「自动排列图标」，主界面顶部会出现提醒，点击即可一键关闭。")));

    m_stack->addWidget(makeStepPage(
        QStringLiteral("第 3 步 / 共 3 步 · 全局快捷键与托盘"),
        QStringLiteral("不用打开窗口，也能随时保存或归位"),
        QStringLiteral("默认全局快捷键（可在设置中自由修改并支持冲突检测）：\n"
                       "• 保存当前屏幕布局：%1\n"
                       "• 立即恢复当前布局：%2\n"
                       "• 显示 / 隐藏主界面：%3")
            .arg(hotkeys.saveLayout, hotkeys.restoreLayout, hotkeys.toggleWindow),
        QStringLiteral("按 Esc 可随时关闭引导。开机自启时 DeskLock 会安静驻留右下角托盘，不弹窗打扰。")));

    cardLay->addWidget(m_stack, 1);

    auto* footer = new QHBoxLayout();
    m_stepIndicator = new QLabel(QStringLiteral("1 / 3"), card);
    m_stepIndicator->setObjectName(QStringLiteral("MutedText"));

    m_prevBtn = new QPushButton(QStringLiteral("上一步"), card);
    m_prevBtn->setEnabled(false);
    m_nextBtn = new QPushButton(QStringLiteral("下一步"), card);
    m_nextBtn->setObjectName(QStringLiteral("PrimaryBtn"));

    connect(m_prevBtn, &QPushButton::clicked, this, &OnboardingDialog::onPrevClicked);
    connect(m_nextBtn, &QPushButton::clicked, this, &OnboardingDialog::onNextClicked);

    footer->addWidget(m_stepIndicator);
    footer->addStretch();
    footer->addWidget(m_prevBtn);
    footer->addWidget(m_nextBtn);
    cardLay->addLayout(footer);

    root->addWidget(card);
    applyDwmLightRoundedWindow(this);
}

void OnboardingDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    QDialog::keyPressEvent(event);
}

void OnboardingDialog::onPrevClicked() {
    const int idx = m_stack->currentIndex();
    if (idx > 0) {
        m_stack->setCurrentIndex(idx - 1);
        m_stepIndicator->setText(QStringLiteral("%1 / 3").arg(idx));
        m_prevBtn->setEnabled(idx - 1 > 0);
        m_nextBtn->setText(QStringLiteral("下一步"));
    }
}

void OnboardingDialog::onNextClicked() {
    const int idx = m_stack->currentIndex();
    if (idx < m_stack->count() - 1) {
        m_stack->setCurrentIndex(idx + 1);
        m_stepIndicator->setText(QStringLiteral("%1 / 3").arg(idx + 2));
        m_prevBtn->setEnabled(true);
        if (idx + 1 == m_stack->count() - 1) {
            m_nextBtn->setText(QStringLiteral("开始使用"));
        }
    } else {
        accept();
    }
}

}  // namespace desklock::ui
