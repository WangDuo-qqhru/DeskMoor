#pragma once

#include <QApplication>
#include <QIcon>
#include <QWidget>

namespace deskmoor::ui {

void applyGlobalLightStyle(QApplication& app);
void applyDwmLightRoundedWindow(QWidget* window);
QIcon createDeskMoorIcon(int size = 64);

}  // namespace deskmoor::ui
