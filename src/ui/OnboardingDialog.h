#pragma once

#include "core/Models.h"

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>

namespace desklock::ui {

class OnboardingDialog : public QDialog {
    Q_OBJECT

public:
    explicit OnboardingDialog(const desklock::HotkeyBindings& hotkeys, QWidget* parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void onNextClicked();
    void onPrevClicked();

private:
    QStackedWidget* m_stack = nullptr;
    QLabel* m_stepIndicator = nullptr;
    QPushButton* m_prevBtn = nullptr;
    QPushButton* m_nextBtn = nullptr;
};

}  // namespace desklock::ui
