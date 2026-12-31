#pragma once

#include <QAction>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

namespace desklock::ui {

class TrayController : public QObject {
    Q_OBJECT

public:
    explicit TrayController(QObject* parent = nullptr);
    ~TrayController() override;

    void setAutoRestoreChecked(bool checked);
    void setAutostartChecked(bool checked);
    void showNotification(const QString& title, const QString& message);
    void hideIcon();

signals:
    void showWindowRequested();
    void saveLayoutRequested();
    void restoreLayoutRequested();
    void autoRestoreToggled(bool checked);
    void autostartToggled(bool checked);
    void quitRequested();

private:
    QSystemTrayIcon* m_tray = nullptr;
    QMenu* m_menu = nullptr;
    QAction* m_actAutoRestore = nullptr;
    QAction* m_actAutostart = nullptr;
};

}  // namespace desklock::ui
