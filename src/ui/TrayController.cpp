#include "TrayController.h"
#include "GlassStyle.h"

namespace deskmoor::ui {

TrayController::TrayController(QObject* parent)
    : QObject(parent) {
    m_tray = new QSystemTrayIcon(createDeskMoorIcon(64), this);
    m_tray->setToolTip(QStringLiteral("DeskMoor — 多分辨率桌面布局守护"));

    m_menu = new QMenu();
    auto* actShow = m_menu->addAction(QStringLiteral("打开 DeskMoor 主界面"));
    m_menu->addSeparator();
    auto* actSave = m_menu->addAction(QStringLiteral("保存当前屏幕布局"));
    auto* actRestore = m_menu->addAction(QStringLiteral("立即恢复当前布局"));
    m_menu->addSeparator();
    m_actAutoRestore = m_menu->addAction(QStringLiteral("切屏自动恢复"));
    m_actAutoRestore->setCheckable(true);
    m_actAutostart = m_menu->addAction(QStringLiteral("开机自动启动"));
    m_actAutostart->setCheckable(true);
    m_menu->addSeparator();
    auto* actQuit = m_menu->addAction(QStringLiteral("退出 DeskMoor"));

    connect(actShow, &QAction::triggered, this, &TrayController::showWindowRequested);
    connect(actSave, &QAction::triggered, this, &TrayController::saveLayoutRequested);
    connect(actRestore, &QAction::triggered, this, &TrayController::restoreLayoutRequested);
    connect(m_actAutoRestore, &QAction::triggered, this, &TrayController::autoRestoreToggled);
    connect(m_actAutostart, &QAction::triggered, this, &TrayController::autostartToggled);
    connect(actQuit, &QAction::triggered, this, &TrayController::quitRequested);

    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            emit showWindowRequested();
        }
    });

    m_tray->setContextMenu(m_menu);
    m_tray->show();
}

TrayController::~TrayController() {
    if (m_tray) {
        m_tray->hide();
    }
    delete m_menu;
    m_menu = nullptr;
}

void TrayController::setAutoRestoreChecked(bool checked) {
    m_actAutoRestore->setChecked(checked);
}

void TrayController::setAutostartChecked(bool checked) {
    m_actAutostart->setChecked(checked);
}

void TrayController::showNotification(const QString& title, const QString& message) {
    if (m_tray && QSystemTrayIcon::supportsMessages()) {
        m_tray->showMessage(title, message, QSystemTrayIcon::Information, 2500);
    }
}

void TrayController::hideIcon() {
    if (m_tray) {
        m_tray->hide();
    }
}

}  // namespace deskmoor::ui
