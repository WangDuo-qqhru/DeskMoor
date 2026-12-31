#include "HotkeyManager.h"

#include <windows.h>

#include <QMap>
#include <QSet>

namespace deskmoor {

namespace {

unsigned int keyTokenToVk(const QString& token) {
    const QString u = token.trimmed().toUpper();
    if (u.size() == 1) {
        const ushort ch = u.at(0).unicode();
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) {
            return ch;
        }
    }
    if (u.startsWith(QLatin1Char('F')) && u.size() >= 2 && u.size() <= 3) {
        bool ok = false;
        const int num = u.mid(1).toInt(&ok);
        if (ok && num >= 1 && num <= 24) {
            return VK_F1 + static_cast<unsigned int>(num - 1);
        }
    }
    static const QMap<QString, unsigned int> special = {
        {QStringLiteral("SPACE"), VK_SPACE},
        {QStringLiteral("ENTER"), VK_RETURN},
        {QStringLiteral("RETURN"), VK_RETURN},
        {QStringLiteral("TAB"), VK_TAB},
        {QStringLiteral("BACKSPACE"), VK_BACK},
        {QStringLiteral("DELETE"), VK_DELETE},
        {QStringLiteral("DEL"), VK_DELETE},
        {QStringLiteral("INSERT"), VK_INSERT},
        {QStringLiteral("INS"), VK_INSERT},
        {QStringLiteral("HOME"), VK_HOME},
        {QStringLiteral("END"), VK_END},
        {QStringLiteral("PGUP"), VK_PRIOR},
        {QStringLiteral("PGDN"), VK_NEXT},
        {QStringLiteral("UP"), VK_UP},
        {QStringLiteral("DOWN"), VK_DOWN},
        {QStringLiteral("LEFT"), VK_LEFT},
        {QStringLiteral("RIGHT"), VK_RIGHT}
    };
    return special.value(u, 0);
}

}  // namespace

HotkeyManager::HotkeyManager(QObject* parent)
    : QObject(parent) {
}

HotkeyManager::~HotkeyManager() {
    unregisterAll();
}

ParsedHotkey HotkeyManager::parseHotkeyString(const QString& text) {
    ParsedHotkey res;
    const QStringList parts = text.split(QLatin1Char('+'), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return res;
    }

    bool hasCtrl = false;
    bool hasAlt = false;
    bool hasShift = false;
    bool hasWin = false;
    QString keyPart;

    for (const QString& raw : parts) {
        const QString p = raw.trimmed().toUpper();
        if (p == QLatin1String("CTRL") || p == QLatin1String("CONTROL")) {
            hasCtrl = true;
        } else if (p == QLatin1String("ALT")) {
            hasAlt = true;
        } else if (p == QLatin1String("SHIFT")) {
            hasShift = true;
        } else if (p == QLatin1String("WIN") || p == QLatin1String("META")) {
            hasWin = true;
        } else {
            keyPart = p;
        }
    }

    const unsigned int vk = keyTokenToVk(keyPart);
    if (vk == 0 || (!hasCtrl && !hasAlt && !hasShift && !hasWin)) {
        return res;
    }

    unsigned int mods = MOD_NOREPEAT;
    QStringList norm;
    if (hasCtrl) { mods |= MOD_CONTROL; norm << QStringLiteral("Ctrl"); }
    if (hasAlt) { mods |= MOD_ALT; norm << QStringLiteral("Alt"); }
    if (hasShift) { mods |= MOD_SHIFT; norm << QStringLiteral("Shift"); }
    if (hasWin) { mods |= MOD_WIN; norm << QStringLiteral("Win"); }
    norm << keyPart;

    res.valid = true;
    res.modifiers = mods;
    res.vk = vk;
    res.normalized = norm.join(QLatin1Char('+'));
    return res;
}

QStringList HotkeyManager::detectDuplicateConflicts(const HotkeyBindings& bindings) {
    QStringList warnings;
    const QList<QPair<QString, QString>> items = {
        {QStringLiteral("保存当前布局"), bindings.saveLayout},
        {QStringLiteral("立即恢复布局"), bindings.restoreLayout},
        {QStringLiteral("显示/隐藏主界面"), bindings.toggleWindow}
    };

    QMap<QString, QString> seen;
    for (const auto& pair : items) {
        const ParsedHotkey parsed = parseHotkeyString(pair.second);
        if (!parsed.valid) {
            warnings << QStringLiteral("「%1」的快捷键格式无效: %2").arg(pair.first, pair.second);
            continue;
        }
        if (seen.contains(parsed.normalized)) {
            warnings << QStringLiteral("「%1」与「%2」绑定了相同的快捷键 %3")
                            .arg(pair.first, seen.value(parsed.normalized), parsed.normalized);
        } else {
            seen.insert(parsed.normalized, pair.first);
        }
    }
    return warnings;
}

bool HotkeyManager::applyBindings(const HotkeyBindings& bindings, QStringList& outWarnings) {
    unregisterAll();
    outWarnings = detectDuplicateConflicts(bindings);

    struct Entry {
        int id;
        QString label;
        QString text;
    } entries[] = {
        {ActionSaveLayout, QStringLiteral("保存当前布局"), bindings.saveLayout},
        {ActionRestoreLayout, QStringLiteral("立即恢复布局"), bindings.restoreLayout},
        {ActionToggleWindow, QStringLiteral("显示/隐藏主界面"), bindings.toggleWindow}
    };

    bool allOk = outWarnings.isEmpty();
    QSet<QString> registered;
    for (const auto& e : entries) {
        const ParsedHotkey parsed = parseHotkeyString(e.text);
        if (!parsed.valid || registered.contains(parsed.normalized)) {
            allOk = false;
            continue;
        }
        if (!RegisterHotKey(nullptr, e.id, parsed.modifiers, parsed.vk)) {
            outWarnings << QStringLiteral("快捷键 %1 已被系统或其他软件占用（%2）")
                               .arg(parsed.normalized, e.label);
            allOk = false;
        } else {
            registered.insert(parsed.normalized);
        }
    }
    return allOk;
}

void HotkeyManager::unregisterAll() {
    UnregisterHotKey(nullptr, ActionSaveLayout);
    UnregisterHotKey(nullptr, ActionRestoreLayout);
    UnregisterHotKey(nullptr, ActionToggleWindow);
}

bool HotkeyManager::nativeEventFilter(const QByteArray& eventType, void* message, qintptr*) {
    if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
        return false;
    }
    auto* msg = static_cast<MSG*>(message);
    if (!msg || msg->message != WM_HOTKEY) {
        return false;
    }

    switch (static_cast<int>(msg->wParam)) {
    case ActionSaveLayout:
        emit saveRequested();
        return true;
    case ActionRestoreLayout:
        emit restoreRequested();
        return true;
    case ActionToggleWindow:
        emit toggleWindowRequested();
        return true;
    default:
        return false;
    }
}

}  // namespace deskmoor
