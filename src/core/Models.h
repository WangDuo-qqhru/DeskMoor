#pragma once

#include <QPoint>
#include <QRect>
#include <QString>
#include <QVector>

namespace deskmoor {

enum class NewIconPolicy {
    AvoidOverlap = 0,
    KeepCurrent = 1
};

struct MonitorSnapshot {
    QString deviceName;
    QRect monitorRect;
    QRect workRect;
    int dpi = 96;
    bool primary = false;

    int scalePercent() const {
        return qRound(static_cast<double>(dpi) * 100.0 / 96.0);
    }
};

enum class DisplayMode {
    Single = 0,
    Extend = 1,
    Clone = 2
};

struct DisplayTopology {
    QString fingerprint;
    QString readableLabel;
    DisplayMode mode = DisplayMode::Single;
    int primaryWidth = 0;
    int primaryHeight = 0;
    int primaryDpi = 96;
    QRect primaryWorkRect;
    QVector<MonitorSnapshot> monitors;

    bool isValid() const {
        return !fingerprint.isEmpty() && primaryWidth > 0 && primaryHeight > 0;
    }
};

struct DesktopIconItem {
    QString id;
    QString displayName;
    bool isFolder = false;
    QPoint pos;
};

struct LayoutProfile {
    QString profileId;
    bool isCustom = false;
    QString fingerprint;
    QString alias;
    QString readableLabel;
    QString savedAtIso;
    int primaryWidth = 0;
    int primaryHeight = 0;
    int primaryDpi = 96;
    QRect workRect;
    QVector<DesktopIconItem> icons;
    QVector<DesktopIconItem> previousIcons;
    QString previousSavedAtIso;

    QString effectiveId() const {
        if (!profileId.isEmpty()) {
            return profileId;
        }
        return isCustom ? QString() : (QStringLiteral("default::") + fingerprint);
    }

    bool hasPreviousBackup() const {
        return !previousIcons.isEmpty();
    }

    bool isValid() const {
        return !fingerprint.isEmpty();
    }
};

struct HotkeyBindings {
    QString saveLayout = QStringLiteral("Ctrl+Alt+S");
    QString restoreLayout = QStringLiteral("Ctrl+Alt+R");
    QString toggleWindow = QStringLiteral("Ctrl+Alt+D");

    bool operator==(const HotkeyBindings& other) const {
        return saveLayout == other.saveLayout
            && restoreLayout == other.restoreLayout
            && toggleWindow == other.toggleWindow;
    }
    bool operator!=(const HotkeyBindings& other) const {
        return !(*this == other);
    }
};

struct AppSettings {
    bool autoRestoreOnDisplayChange = true;
    bool autoSaveOnNewDisplay = true;
    bool autoSaveOnDesktopChange = true;
    int autoSaveDebounceSec = 6;
    int debounceMs = 600;
    NewIconPolicy newIconPolicy = NewIconPolicy::AvoidOverlap;
    bool closeToTray = true;
    bool showToastNotifications = true;
    bool onboardingCompleted = false;
    QString exportDirectory;
    HotkeyBindings hotkeys;

    bool operator==(const AppSettings& other) const {
        return autoRestoreOnDisplayChange == other.autoRestoreOnDisplayChange
            && autoSaveOnNewDisplay == other.autoSaveOnNewDisplay
            && autoSaveOnDesktopChange == other.autoSaveOnDesktopChange
            && autoSaveDebounceSec == other.autoSaveDebounceSec
            && debounceMs == other.debounceMs
            && newIconPolicy == other.newIconPolicy
            && closeToTray == other.closeToTray
            && showToastNotifications == other.showToastNotifications
            && onboardingCompleted == other.onboardingCompleted
            && exportDirectory == other.exportDirectory
            && hotkeys == other.hotkeys;
    }
    bool operator!=(const AppSettings& other) const {
        return !(*this == other);
    }
};

struct RestoreResult {
    bool success = false;
    int restoredCount = 0;
    int placedNewCount = 0;
    int skippedCount = 0;
    QString backendUsed;
    QString errorMessage;
};

}  // namespace deskmoor
