#pragma once

#include <QApplication>
#include <QIcon>
#include <QWidget>

namespace desklock::ui {

void applyGlobalLightStyle(QApplication& app);
void applyDwmLightRoundedWindow(QWidget* window);
QIcon createDeskLockIcon(int size = 64);

}  // namespace desklock::ui
