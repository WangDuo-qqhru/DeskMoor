#include "ConfigStore.h"

#include <windows.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace desklock {

namespace {

QJsonObject rectToJson(const QRect& r) {
    return QJsonObject{
        {QStringLiteral("x"), r.x()},
        {QStringLiteral("y"), r.y()},
        {QStringLiteral("w"), r.width()},
        {QStringLiteral("h"), r.height()}
    };
}

QRect jsonToRect(const QJsonObject& obj) {
    return QRect(obj.value(QStringLiteral("x")).toInt(),
                 obj.value(QStringLiteral("y")).toInt(),
                 obj.value(QStringLiteral("w")).toInt(),
                 obj.value(QStringLiteral("h")).toInt());
}

QJsonArray iconsToJsonArray(const QVector<DesktopIconItem>& icons) {
    QJsonArray arr;
    for (const auto& icon : icons) {
        arr.append(QJsonObject{
            {QStringLiteral("id"), icon.id},
            {QStringLiteral("name"), icon.displayName},
            {QStringLiteral("isFolder"), icon.isFolder},
            {QStringLiteral("x"), icon.pos.x()},
            {QStringLiteral("y"), icon.pos.y()}
        });
    }
    return arr;
}

QVector<DesktopIconItem> jsonArrayToIcons(const QJsonArray& arr) {
    QVector<DesktopIconItem> list;
    list.reserve(arr.size());
    for (const auto& val : arr) {
        const QJsonObject o = val.toObject();
        DesktopIconItem item;
        item.id = o.value(QStringLiteral("id")).toString();
        item.displayName = o.value(QStringLiteral("name")).toString();
        item.isFolder = o.value(QStringLiteral("isFolder")).toBool();
        item.pos = QPoint(o.value(QStringLiteral("x")).toInt(), o.value(QStringLiteral("y")).toInt());
        if (!item.id.isEmpty() || !item.displayName.isEmpty()) {
            list.append(item);
        }
    }
    return list;
}

QString makeCustomProfileId() {
    return QStringLiteral("custom::") + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString resolveStorageKey(const LayoutProfile& p) {
    if (!p.profileId.isEmpty()) {
        return p.profileId;
    }
    return p.isCustom ? makeCustomProfileId() : (QStringLiteral("default::") + p.fingerprint);
}

bool matchesProfileKey(const LayoutProfile& p, const QString& keyOrFp) {
    if (p.profileId == keyOrFp) {
        return true;
    }
    return !p.isCustom && p.fingerprint == keyOrFp;
}

QJsonObject profileToJson(const LayoutProfile& p) {
    QJsonObject obj{
        {QStringLiteral("profileId"), resolveStorageKey(p)},
        {QStringLiteral("isCustom"), p.isCustom},
        {QStringLiteral("fingerprint"), p.fingerprint},
        {QStringLiteral("alias"), p.alias},
        {QStringLiteral("readableLabel"), p.readableLabel},
        {QStringLiteral("savedAtIso"), p.savedAtIso},
        {QStringLiteral("primaryWidth"), p.primaryWidth},
        {QStringLiteral("primaryHeight"), p.primaryHeight},
        {QStringLiteral("primaryDpi"), p.primaryDpi},
        {QStringLiteral("workRect"), rectToJson(p.workRect)},
        {QStringLiteral("icons"), iconsToJsonArray(p.icons)}
    };
    if (!p.previousIcons.isEmpty()) {
        obj.insert(QStringLiteral("previousIcons"), iconsToJsonArray(p.previousIcons));
        obj.insert(QStringLiteral("previousSavedAtIso"), p.previousSavedAtIso);
    }
    return obj;
}

LayoutProfile jsonToProfile(const QJsonObject& obj) {
    LayoutProfile p;
    p.isCustom = obj.value(QStringLiteral("isCustom")).toBool(false);
    p.fingerprint = obj.value(QStringLiteral("fingerprint")).toString();
    p.profileId = obj.value(QStringLiteral("profileId")).toString();
    if (p.profileId.isEmpty() && !p.fingerprint.isEmpty()) {
        p.profileId = p.isCustom ? makeCustomProfileId() : (QStringLiteral("default::") + p.fingerprint);
    }
    p.alias = obj.value(QStringLiteral("alias")).toString();
    p.readableLabel = obj.value(QStringLiteral("readableLabel")).toString();
    p.savedAtIso = obj.value(QStringLiteral("savedAtIso")).toString();
    p.primaryWidth = obj.value(QStringLiteral("primaryWidth")).toInt();
    p.primaryHeight = obj.value(QStringLiteral("primaryHeight")).toInt();
    p.primaryDpi = obj.value(QStringLiteral("primaryDpi")).toInt(96);
    p.workRect = jsonToRect(obj.value(QStringLiteral("workRect")).toObject());
    p.icons = jsonArrayToIcons(obj.value(QStringLiteral("icons")).toArray());
    p.previousIcons = jsonArrayToIcons(obj.value(QStringLiteral("previousIcons")).toArray());
    p.previousSavedAtIso = obj.value(QStringLiteral("previousSavedAtIso")).toString();
    return p;
}

QJsonObject settingsToJson(const AppSettings& s) {
    return QJsonObject{
        {QStringLiteral("autoRestoreOnDisplayChange"), s.autoRestoreOnDisplayChange},
        {QStringLiteral("autoSaveOnNewDisplay"), s.autoSaveOnNewDisplay},
        {QStringLiteral("autoSaveOnDesktopChange"), s.autoSaveOnDesktopChange},
        {QStringLiteral("autoSaveDebounceSec"), s.autoSaveDebounceSec},
        {QStringLiteral("debounceMs"), s.debounceMs},
        {QStringLiteral("newIconPolicy"), static_cast<int>(s.newIconPolicy)},
        {QStringLiteral("closeToTray"), s.closeToTray},
        {QStringLiteral("showToastNotifications"), s.showToastNotifications},
        {QStringLiteral("onboardingCompleted"), s.onboardingCompleted},
        {QStringLiteral("hotkeys"), QJsonObject{
            {QStringLiteral("saveLayout"), s.hotkeys.saveLayout},
            {QStringLiteral("restoreLayout"), s.hotkeys.restoreLayout},
            {QStringLiteral("toggleWindow"), s.hotkeys.toggleWindow}
        }}
    };
}

AppSettings jsonToSettings(const QJsonObject& obj) {
    AppSettings s;
    if (obj.contains(QStringLiteral("autoRestoreOnDisplayChange"))) {
        s.autoRestoreOnDisplayChange = obj.value(QStringLiteral("autoRestoreOnDisplayChange")).toBool(true);
    }
    if (obj.contains(QStringLiteral("autoSaveOnNewDisplay"))) {
        s.autoSaveOnNewDisplay = obj.value(QStringLiteral("autoSaveOnNewDisplay")).toBool(true);
    }
    if (obj.contains(QStringLiteral("autoSaveOnDesktopChange"))) {
        s.autoSaveOnDesktopChange = obj.value(QStringLiteral("autoSaveOnDesktopChange")).toBool(true);
    }
    if (obj.contains(QStringLiteral("autoSaveDebounceSec"))) {
        s.autoSaveDebounceSec = qBound(2, obj.value(QStringLiteral("autoSaveDebounceSec")).toInt(6), 30);
    }
    if (obj.contains(QStringLiteral("debounceMs"))) {
        s.debounceMs = qBound(200, obj.value(QStringLiteral("debounceMs")).toInt(600), 10000);
    }
    if (obj.contains(QStringLiteral("newIconPolicy"))) {
        const int policy = obj.value(QStringLiteral("newIconPolicy")).toInt(0);
        s.newIconPolicy = (policy == 1) ? NewIconPolicy::KeepCurrent : NewIconPolicy::AvoidOverlap;
    }
    if (obj.contains(QStringLiteral("closeToTray"))) {
        s.closeToTray = obj.value(QStringLiteral("closeToTray")).toBool(true);
    }
    if (obj.contains(QStringLiteral("showToastNotifications"))) {
        s.showToastNotifications = obj.value(QStringLiteral("showToastNotifications")).toBool(true);
    }
    if (obj.contains(QStringLiteral("onboardingCompleted"))) {
        s.onboardingCompleted = obj.value(QStringLiteral("onboardingCompleted")).toBool(false);
    }
    const QJsonObject hk = obj.value(QStringLiteral("hotkeys")).toObject();
    if (!hk.isEmpty()) {
        const QString saveKey = hk.value(QStringLiteral("saveLayout")).toString().trimmed();
        const QString restoreKey = hk.value(QStringLiteral("restoreLayout")).toString().trimmed();
        const QString toggleKey = hk.value(QStringLiteral("toggleWindow")).toString().trimmed();
        if (!saveKey.isEmpty()) s.hotkeys.saveLayout = saveKey;
        if (!restoreKey.isEmpty()) s.hotkeys.restoreLayout = restoreKey;
        if (!toggleKey.isEmpty()) s.hotkeys.toggleWindow = toggleKey;
    }
    return s;
}

bool writeAtomically(const QString& targetPath, const QByteArray& data, QString& outError) {
    QFileInfo fi(targetPath);
    QDir dir = fi.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        outError = QStringLiteral("无法创建配置目录: %1").arg(dir.absolutePath());
        return false;
    }

    const QString tmpPath = targetPath + QStringLiteral(".tmp");
    QFile tmp(tmpPath);
    if (!tmp.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        outError = QStringLiteral("无法写入临时配置文件: %1").arg(tmp.errorString());
        return false;
    }
    if (tmp.write(data) != data.size() || !tmp.flush()) {
        outError = QStringLiteral("写入配置数据失败: %1").arg(tmp.errorString());
        tmp.close();
        QFile::remove(tmpPath);
        return false;
    }
    tmp.close();

    const std::wstring wTmp = tmpPath.toStdWString();
    const std::wstring wDst = targetPath.toStdWString();
    if (!MoveFileExW(wTmp.c_str(), wDst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        outError = QStringLiteral("原子替换配置文件失败 (Win32=%1)").arg(GetLastError());
        QFile::remove(tmpPath);
        return false;
    }
    return true;
}

}  // namespace

QString ConfigStore::defaultConfigPath() {
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (base.isEmpty()) {
        base = QDir::currentPath();
    }
    return QDir(base).filePath(QStringLiteral("config.json"));
}

ConfigStore::ConfigStore(const QString& configPath)
    : m_configPath(configPath.isEmpty() ? defaultConfigPath() : configPath) {
    QString err;
    loadLocked(err);
}

AppSettings ConfigStore::settings() const {
    std::shared_lock lock(m_mutex);
    return m_settings;
}

bool ConfigStore::updateSettings(const AppSettings& settings, QString& outError) {
    std::unique_lock lock(m_mutex);
    m_settings = settings;
    return saveLocked(outError);
}

QVector<LayoutProfile> ConfigStore::profiles() const {
    std::shared_lock lock(m_mutex);
    return m_profiles;
}

std::optional<LayoutProfile> ConfigStore::profileById(const QString& profileId) const {
    std::shared_lock lock(m_mutex);
    for (const auto& p : m_profiles) {
        if (matchesProfileKey(p, profileId)) {
            return p;
        }
    }
    return std::nullopt;
}

std::optional<LayoutProfile> ConfigStore::defaultProfileByFingerprint(const QString& fingerprint) const {
    std::shared_lock lock(m_mutex);
    for (const auto& p : m_profiles) {
        if (!p.isCustom && p.fingerprint == fingerprint) {
            return p;
        }
    }
    return std::nullopt;
}

std::optional<LayoutProfile> ConfigStore::fallbackDefaultByPrimary(int width, int height, int dpi) const {
    if (width <= 0 || height <= 0) {
        return std::nullopt;
    }
    std::shared_lock lock(m_mutex);
    for (const auto& p : m_profiles) {
        if (!p.isCustom && p.primaryWidth == width && p.primaryHeight == height && p.primaryDpi == dpi) {
            return p;
        }
    }
    return std::nullopt;
}

std::optional<LayoutProfile> ConfigStore::profileByFingerprint(const QString& fingerprint) const {
    return defaultProfileByFingerprint(fingerprint);
}

bool ConfigStore::upsertProfile(const LayoutProfile& profile, QString& outError, bool preserveBackup) {
    if (!profile.isValid()) {
        outError = QStringLiteral("无效的布局指纹");
        return false;
    }
    LayoutProfile normalized = profile;
    normalized.profileId = resolveStorageKey(normalized);

    std::unique_lock lock(m_mutex);
    bool updated = false;
    for (auto& existing : m_profiles) {
        if (existing.profileId == normalized.profileId) {
            if (preserveBackup && !existing.icons.isEmpty()) {
                normalized.previousIcons = existing.icons;
                normalized.previousSavedAtIso = existing.savedAtIso;
            }
            existing = std::move(normalized);
            updated = true;
            break;
        }
    }
    if (!updated) {
        m_profiles.append(std::move(normalized));
    }
    return saveLocked(outError);
}

bool ConfigStore::duplicateAsCustomProfile(const LayoutProfile& source,
                                           const QString& customAlias,
                                           LayoutProfile& outCreated,
                                           QString& outError) {
    if (!source.isValid()) {
        outError = QStringLiteral("无效的源布局");
        return false;
    }
    LayoutProfile copy = source;
    copy.isCustom = true;
    copy.profileId = makeCustomProfileId();
    copy.alias = customAlias.trimmed().isEmpty()
        ? QStringLiteral("%1 (自定义)").arg(source.alias.isEmpty() ? source.readableLabel : source.alias)
        : customAlias.trimmed();
    copy.previousIcons.clear();
    copy.previousSavedAtIso.clear();

    std::unique_lock lock(m_mutex);
    m_profiles.append(copy);
    if (!saveLocked(outError)) {
        m_profiles.pop_back();
        return false;
    }
    outCreated = copy;
    return true;
}

bool ConfigStore::rollbackProfileToPrevious(const QString& profileIdOrFp,
                                            LayoutProfile& outRolledBack,
                                            QString& outError) {
    std::unique_lock lock(m_mutex);
    for (auto& existing : m_profiles) {
        if (matchesProfileKey(existing, profileIdOrFp)) {
            if (existing.previousIcons.isEmpty()) {
                outError = QStringLiteral("该布局档暂无上一版备份可回退");
                return false;
            }
            QVector<DesktopIconItem> tmpIcons = std::move(existing.icons);
            QString tmpTime = std::move(existing.savedAtIso);
            existing.icons = std::move(existing.previousIcons);
            existing.savedAtIso = std::move(existing.previousSavedAtIso);
            existing.previousIcons = std::move(tmpIcons);
            existing.previousSavedAtIso = std::move(tmpTime);
            outRolledBack = existing;
            return saveLocked(outError);
        }
    }
    outError = QStringLiteral("未找到目标布局档");
    return false;
}

bool ConfigStore::renameProfile(const QString& profileIdOrFp, const QString& newAlias, QString& outError) {
    std::unique_lock lock(m_mutex);
    for (auto& existing : m_profiles) {
        if (matchesProfileKey(existing, profileIdOrFp)) {
            existing.alias = newAlias.trimmed();
            return saveLocked(outError);
        }
    }
    outError = QStringLiteral("未找到目标布局档");
    return false;
}

bool ConfigStore::removeProfile(const QString& profileIdOrFp, QString& outError) {
    std::unique_lock lock(m_mutex);
    const auto oldSize = m_profiles.size();
    m_profiles.erase(
        std::remove_if(m_profiles.begin(), m_profiles.end(),
                       [&](const LayoutProfile& p) { return matchesProfileKey(p, profileIdOrFp); }),
        m_profiles.end());
    if (m_profiles.size() == oldSize) {
        outError = QStringLiteral("未找到目标布局档");
        return false;
    }
    return saveLocked(outError);
}

bool ConfigStore::exportToFile(const QString& filePath, QString& outError) const {
    std::shared_lock lock(m_mutex);
    QJsonArray profArr;
    for (const auto& p : m_profiles) {
        profArr.append(profileToJson(p));
    }
    QJsonObject root{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("app"), QStringLiteral("DeskLock")},
        {QStringLiteral("settings"), settingsToJson(m_settings)},
        {QStringLiteral("profiles"), profArr}
    };
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return writeAtomically(filePath, bytes, outError);
}

bool ConfigStore::importFromFile(const QString& filePath, int& outImportedCount, QString& outError) {
    outImportedCount = 0;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        outError = QStringLiteral("无法打开导入文件: %1").arg(f.errorString());
        return false;
    }
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        outError = QStringLiteral("JSON 格式错误: %1").arg(parseErr.errorString());
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray arr = root.value(QStringLiteral("profiles")).toArray();

    std::unique_lock lock(m_mutex);
    for (const auto& val : arr) {
        LayoutProfile p = jsonToProfile(val.toObject());
        if (!p.isValid()) {
            continue;
        }
        // 导入的配置永远作为用户独立的自定义配置，绝不覆盖软件按屏幕指纹管理的默认配置
        p.isCustom = true;
        p.profileId = makeCustomProfileId();
        p.previousIcons.clear();
        p.previousSavedAtIso.clear();
        if (p.alias.isEmpty()) {
            p.alias = QStringLiteral("导入配置 (%1)").arg(p.readableLabel);
        }
        m_profiles.append(std::move(p));
        ++outImportedCount;
    }
    return saveLocked(outError);
}

bool ConfigStore::reload(QString& outError) {
    std::unique_lock lock(m_mutex);
    return loadLocked(outError);
}

bool ConfigStore::loadLocked(QString& outError) {
    QFile f(m_configPath);
    if (!f.exists()) {
        m_settings = AppSettings{};
        m_profiles.clear();
        return true;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        outError = QStringLiteral("无法读取配置文件: %1").arg(f.errorString());
        return false;
    }
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        outError = QStringLiteral("配置文件解析失败: %1").arg(parseErr.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    m_settings = jsonToSettings(root.value(QStringLiteral("settings")).toObject());

    m_profiles.clear();
    const QJsonArray profArr = root.value(QStringLiteral("profiles")).toArray();
    m_profiles.reserve(profArr.size());
    for (const auto& val : profArr) {
        LayoutProfile p = jsonToProfile(val.toObject());
        if (p.isValid()) {
            m_profiles.append(p);
        }
    }
    return true;
}

bool ConfigStore::saveLocked(QString& outError) const {
    QJsonArray profArr;
    for (const auto& p : m_profiles) {
        profArr.append(profileToJson(p));
    }
    QJsonObject root{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("app"), QStringLiteral("DeskLock")},
        {QStringLiteral("settings"), settingsToJson(m_settings)},
        {QStringLiteral("profiles"), profArr}
    };
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return writeAtomically(m_configPath, bytes, outError);
}

}  // namespace desklock
