#pragma once

#include "Models.h"

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QStringList>

namespace deskmoor {

struct ParsedHotkey {
    bool valid = false;
    unsigned int modifiers = 0;
    unsigned int vk = 0;
    QString normalized;
};

class HotkeyManager : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    enum ActionId {
        ActionSaveLayout = 1001,
        ActionRestoreLayout = 1002,
        ActionToggleWindow = 1003
    };

    explicit HotkeyManager(QObject* parent = nullptr);
    ~HotkeyManager() override;

    static ParsedHotkey parseHotkeyString(const QString& text);
    static QStringList detectDuplicateConflicts(const HotkeyBindings& bindings);

    bool applyBindings(const HotkeyBindings& bindings, QStringList& outWarnings);
    void unregisterAll();

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

signals:
    void saveRequested();
    void restoreRequested();
    void toggleWindowRequested();
};

}  // namespace deskmoor
