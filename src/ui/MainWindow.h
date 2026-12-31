#pragma once

#include "LayoutMinimapWidget.h"
#include "ToastOverlay.h"
#include "core/ConfigStore.h"
#include "core/DesktopService.h"
#include "core/DisplayMonitor.h"
#include "core/GuardianController.h"

#include <QAction>
#include <QCheckBox>
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>

namespace deskmoor::ui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(deskmoor::ConfigStore& store,
               deskmoor::DesktopService& service,
               deskmoor::DisplayMonitor& monitor,
               deskmoor::GuardianController& guardian,
               QWidget* parent = nullptr);

    void showOnboardingIfNeeded(bool force = false);
    void showAndRaise();
    void prepareToQuit();

signals:
    void hiddenToTray();

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onRestoreClicked();
    void onRollbackSavedClicked();
    void onProfilesUpdated(const QString& focusFingerprint);
    void onTopologyChanged(const deskmoor::DisplayTopology& topo);
    void onProfileSelectionChanged();
    void onRenameSelectedProfile();
    void onDeleteSelectedProfile();
    void onExportSelectedProfile();
    void onExportAllProfiles();
    void onOpenExportDirectory();
    void onImportProfiles();
    void onSaveAsCustomProfile();
    void onOpenSettings();
    void onDisableAutoArrange();
    void onSwitchPreviewMode(int index);

private:
    void refreshTopBar();
    void refreshProfileList(const QString& preferFingerprint = QString());
    void refreshPreviewArea();
    void checkAutoArrangeBanner();

    deskmoor::ConfigStore& m_store;
    deskmoor::DesktopService& m_service;
    deskmoor::DisplayMonitor& m_monitor;
    deskmoor::GuardianController& m_guardian;

    bool m_quitting = false;

    QLabel* m_topoChip = nullptr;
    QLabel* m_iconCountChip = nullptr;
    QCheckBox* m_autoRestoreSwitch = nullptr;
    QLabel* m_statusChip = nullptr;
    QFrame* m_autoArrangeBanner = nullptr;

    QListWidget* m_profileList = nullptr;
    QLabel* m_profileCountBadge = nullptr;
    QPushButton* m_btnSaveCustom = nullptr;
    QPushButton* m_btnImport = nullptr;
    QPushButton* m_btnExport = nullptr;
    QAction* m_actExportSelected = nullptr;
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
    QPushButton* m_btnRollbackSaved = nullptr;
    QPushButton* m_btnRename = nullptr;
    QPushButton* m_btnDelete = nullptr;

    ToastOverlay* m_toast = nullptr;
};

}  // namespace deskmoor::ui
