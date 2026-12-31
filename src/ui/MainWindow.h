#pragma once

#include "LayoutMinimapWidget.h"
#include "ToastOverlay.h"
#include "core/ConfigStore.h"
#include "core/DesktopChangeWatcher.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/HotkeyManager.h"

#include <QCheckBox>
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>

namespace desklock::ui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(desklock::ConfigStore& store,
               desklock::DesktopService& service,
               desklock::DisplayMonitor& monitor,
               desklock::DesktopChangeWatcher& watcher,
               desklock::HotkeyManager& hotkeys,
               QWidget* parent = nullptr);

    void showOnboardingIfNeeded(bool force = false);
    void showAndRaise();

public slots:
    void onSaveCurrentLayout();
    void onRestoreSelectedOrCurrent();
    void onUndoRestore();
    void onToggleAutoRestore(bool enabled);
    void onToggleAutostart(bool enabled);
    void onQuitRequested();

signals:
    void autoRestoreChanged(bool enabled);
    void autostartChanged(bool enabled);
    void trayNotifyRequested(const QString& title, const QString& message);

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onDisplayChangeStarted();
    void onTopologyChanged(const desklock::DisplayTopology& topo);
    void onTopologySettled(const desklock::DisplayTopology& topo);
    void onDesktopChangeSettled();
    void onStartupAutoSaveCheck();
    void onProfileSelectionChanged();
    void onRenameSelectedProfile();
    void onDeleteSelectedProfile();
    void onExportProfiles();
    void onImportProfiles();
    void onOpenSettings();
    void onDisableAutoArrange();
    void onSwitchPreviewMode(int index);

private:
    void refreshTopBar();
    void refreshProfileList(const QString& preferFingerprint = QString());
    void refreshPreviewArea();
    void checkAutoArrangeBanner();
    void scheduleMemoryTrim();

    desklock::ConfigStore& m_store;
    desklock::DesktopService& m_service;
    desklock::DisplayMonitor& m_monitor;
    desklock::DesktopChangeWatcher& m_watcher;
    desklock::HotkeyManager& m_hotkeys;

    bool m_quitting = false;

    QLabel* m_topoChip = nullptr;
    QLabel* m_iconCountChip = nullptr;
    QCheckBox* m_autoRestoreSwitch = nullptr;
    QLabel* m_statusChip = nullptr;
    QFrame* m_autoArrangeBanner = nullptr;

    QListWidget* m_profileList = nullptr;
    QLabel* m_previewTitle = nullptr;
    QLabel* m_previewMeta = nullptr;
    QPushButton* m_btnModeMinimap = nullptr;
    QPushButton* m_btnModeTable = nullptr;
    QStackedWidget* m_previewStack = nullptr;
    LayoutMinimapWidget* m_minimap = nullptr;
    QTableWidget* m_iconTable = nullptr;

    QPushButton* m_btnSave = nullptr;
    QPushButton* m_btnRestore = nullptr;
    QPushButton* m_btnUndo = nullptr;
    QPushButton* m_btnRename = nullptr;
    QPushButton* m_btnDelete = nullptr;

    ToastOverlay* m_toast = nullptr;
};

}  // namespace desklock::ui
