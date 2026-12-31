#pragma once

#include "core/Models.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace deskmoor::ui {

class HotkeyRecorderEdit : public QLineEdit {
    Q_OBJECT

public:
    explicit HotkeyRecorderEdit(const QString& initial, QWidget* parent = nullptr);
    void setHotkeyText(const QString& text);
    bool isRecording() const { return m_recording; }

signals:
    void hotkeyChanged(const QString& text);

protected:
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    bool m_recording = false;
    QString m_committed;
};

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(const deskmoor::AppSettings& currentSettings,
                   bool currentAutostart,
                   QWidget* parent = nullptr);

    bool hasPendingChanges() const;

signals:
    void settingsApplied(const deskmoor::AppSettings& newSettings, bool autostartEnabled);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void evaluateDirtyState();
    void onSearchTextChanged(const QString& text);
    void onResetAllDefaults();
    void onBrowseExportDir();
    void onOpenExportDir();
    void onResetExportDir();
    void onApplyClicked();

private:
    deskmoor::AppSettings gatherDraftSettings() const;

    deskmoor::AppSettings m_savedSettings;
    bool m_savedAutostart = false;
    QString m_draftExportDir;

    QCheckBox* m_chkAutoRestore = nullptr;
    QCheckBox* m_chkAutoSaveNewDisplay = nullptr;
    QCheckBox* m_chkAutoSaveDesktopChange = nullptr;
    QComboBox* m_cmbDebounce = nullptr;
    QComboBox* m_cmbNewIcon = nullptr;
    QCheckBox* m_chkCloseToTray = nullptr;
    QCheckBox* m_chkToast = nullptr;
    QCheckBox* m_chkAutostart = nullptr;
    QLineEdit* m_exportDirEdit = nullptr;

    QLineEdit* m_searchEdit = nullptr;
    QWidget* m_rowSave = nullptr;
    QWidget* m_rowRestore = nullptr;
    QWidget* m_rowToggle = nullptr;
    HotkeyRecorderEdit* m_hkSave = nullptr;
    HotkeyRecorderEdit* m_hkRestore = nullptr;
    HotkeyRecorderEdit* m_hkToggle = nullptr;
    QLabel* m_conflictLabel = nullptr;

    QFrame* m_pendingBanner = nullptr;
    QPushButton* m_applyBtn = nullptr;
};

}  // namespace deskmoor::ui
