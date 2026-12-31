#pragma once

#include <QLabel>
#include <QTimer>
#include <QWidget>

namespace desklock::ui {

class ToastOverlay : public QWidget {
    Q_OBJECT

public:
    explicit ToastOverlay(QWidget* parent);
    void showMessage(const QString& text, bool isWarning = false, int durationMs = 2300);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QLabel* m_label = nullptr;
    QTimer m_hideTimer;
    bool m_isWarning = false;
};

}  // namespace desklock::ui
