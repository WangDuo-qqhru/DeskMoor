#include "ConfigStore.h"

#include <windows.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace deskmoor {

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
        {QStringLiteral("exportDirectory"), s.exportDirectory},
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
    if (obj.contains(QStringLiteral("exportDirectory"))) {
        s.exportDirectory = obj.value(QStringLiteral("exportDirectory")).toString().trimmed();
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

bool isProtectedSystemDir(const QString& dirPath) {
    const QString norm = QDir::cleanPath(dirPath).toLower();
    return norm.contains(QStringLiteral("/program files"))
        || norm.contains(QStringLiteral("/windows/"))
        || norm.endsWith(QStringLiteral("/windows"));
}

bool probeWritableDirectory(const QString& dirPath) {
    if (dirPath.trimmed().isEmpty()) {
        return false;
    }
    QDir dir(dirPath);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }
    const QString probeFile = dir.filePath(QStringLiteral(".deskmoor_write_probe_%1.tmp")
                                               .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    QFile f(probeFile);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    f.close();
    QFile::remove(probeFile);
    return true;
}

QString sanitizeFileNameSegment(const QString& raw, int maxLen = 64) {
    QString s = raw.trimmed();
    s.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|\\r\\n\\t]+")), QStringLiteral("_"));
    s.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral("_"));
    s.replace(QRegularExpression(QStringLiteral("_+")), QStringLiteral("_"));
    while (s.startsWith(QLatin1Char('_')) || s.startsWith(QLatin1Char('.'))) {
        s.remove(0, 1);
    }
    while (s.endsWith(QLatin1Char('_')) || s.endsWith(QLatin1Char('.'))) {
        s.chop(1);
    }
    if (maxLen > 0 && s.size() > maxLen) {
        s = s.left(maxLen);
        while (s.endsWith(QLatin1Char('_'))) {
            s.chop(1);
        }
    }
    return s;
}

QString normalizeResolutionSegment(const QString& readableLabel,
                                   int primaryWidth,
                                   int primaryHeight,
                                   int primaryDpi,
                                   QString* outModeTag = nullptr) {
    QString label = readableLabel.trimmed();
    QString modeTag;
    if (label.startsWith(QStringLiteral("[单屏]"))) {
        modeTag = QStringLiteral("单屏");
        label = label.mid(4).trimmed();
    } else if (label.startsWith(QStringLiteral("[扩展]"))) {
        modeTag = QStringLiteral("扩展");
        label = label.mid(4).trimmed();
    } else if (label.startsWith(QStringLiteral("[复制]"))) {
        modeTag = QStringLiteral("复制");
        label = label.mid(4).trimmed();
    }
    if (outModeTag) {
        *outModeTag = modeTag;
    }

    if (label.isEmpty() && primaryWidth > 0 && primaryHeight > 0) {
        const int pct = qRound(static_cast<double>(primaryDpi > 0 ? primaryDpi : 96) * 100.0 / 96.0);
        label = QStringLiteral("%1x%2@%3%").arg(primaryWidth).arg(primaryHeight).arg(pct);
    }

    label.replace(QChar(0x00D7), QLatin1Char('x'));
    label.replace(QStringLiteral(" + "), QStringLiteral("+"));
    label.replace(QRegularExpression(QStringLiteral("\\s*\\((\\d+%)\\)")), QStringLiteral("@\\1"));
    label.replace(QLatin1Char(' '), QLatin1Char('_'));
    return sanitizeFileNameSegment(label, 80);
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

QString ConfigStore::legacyConfigPathFor(const QString& targetConfigPath) {
    const QFileInfo fi(targetConfigPath);
    const QDir parentDir = fi.dir();
    if (parentDir.dirName().compare(QStringLiteral("DeskMoor"), Qt::CaseInsensitive) != 0) {
        return QString();
    }
    QDir rootDir = parentDir;
    if (!rootDir.cdUp()) {
        return QString();
    }
    return QDir(rootDir.filePath(QStringLiteral("DeskLock"))).filePath(fi.fileName());
}

QString ConfigStore::defaultExportDirectory(const QString& appDirOverride) {
    const QString appDir = !appDirOverride.trimmed().isEmpty()
        ? QDir::cleanPath(appDirOverride.trimmed())
        : (QCoreApplication::instance() ? QCoreApplication::applicationDirPath() : QString());

    if (!appDir.isEmpty() && !isProtectedSystemDir(appDir)) {
        const QString candidate = QDir(appDir).filePath(QStringLiteral("Exports"));
        if (probeWritableDirectory(candidate)) {
            return QDir::toNativeSeparators(QDir::cleanPath(candidate));
        }
    }

    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (!docs.isEmpty()) {
        const QString candidate = QDir(docs).filePath(QStringLiteral("DeskMoor/Exports"));
        if (probeWritableDirectory(candidate)) {
            return QDir::toNativeSeparators(QDir::cleanPath(candidate));
        }
    }

    const QString fallback = QFileInfo(defaultConfigPath()).dir().filePath(QStringLiteral("Exports"));
    return QDir::toNativeSeparators(QDir::cleanPath(fallback));
}

QString ConfigStore::resolveExportDirectory(const AppSettings& settings, const QString& appDirOverride) {
    const QString custom = settings.exportDirectory.trimmed();
    if (!custom.isEmpty()) {
        return QDir::toNativeSeparators(QDir::cleanPath(custom));
    }
    return defaultExportDirectory(appDirOverride);
}

bool ConfigStore::ensureExportDirectory(const QString& dirPath, QString& outError) {
    const QString trimmed = dirPath.trimmed();
    if (trimmed.isEmpty()) {
        outError = QStringLiteral("导出目录路径为空");
        return false;
    }
    QDir dir(trimmed);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        outError = QStringLiteral("无法创建导出目录: %1").arg(QDir::toNativeSeparators(trimmed));
        return false;
    }
    return true;
}

QString ConfigStore::buildResolutionExportFileName(const LayoutProfile& profile, const QDateTime& now) {
    QString modeTag;
    QString resSeg = normalizeResolutionSegment(
        profile.readableLabel,
        profile.primaryWidth,
        profile.primaryHeight,
        profile.primaryDpi,
        &modeTag);
    if (resSeg.isEmpty()) {
        resSeg = QStringLiteral("未知分辨率");
    }

    QStringList parts;
    parts << resSeg;
    if (!modeTag.isEmpty()) {
        parts << modeTag;
    }
    if (profile.isCustom) {
        const QString cleanAlias = sanitizeFileNameSegment(profile.alias, 24);
        if (!cleanAlias.isEmpty() && cleanAlias != resSeg) {
            parts << cleanAlias;
        }
    }
    const QDateTime stamp = now.isValid() ? now : QDateTime::currentDateTime();
    parts << stamp.toString(QStringLiteral("yyyyMMdd_HHmmss"));
    return parts.join(QLatin1Char('_')) + QStringLiteral(".json");
}

QString ConfigStore::buildAllProfilesExportFileName(const DisplayTopology& currentTopo, const QDateTime& now) {
    QStringList parts;
    parts << QStringLiteral("DeskMoor_全部布局");
    if (currentTopo.isValid()) {
        const QString resSeg = normalizeResolutionSegment(
            currentTopo.readableLabel,
            currentTopo.primaryWidth,
            currentTopo.primaryHeight,
            currentTopo.primaryDpi);
        if (!resSeg.isEmpty()) {
            parts << resSeg;
        }
    }
    const QDateTime stamp = now.isValid() ? now : QDateTime::currentDateTime();
    parts << stamp.toString(QStringLiteral("yyyyMMdd_HHmmss"));
    return parts.join(QLatin1Char('_')) + QStringLiteral(".json");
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
        {QStringLiteral("app"), QStringLiteral("DeskMoor")},
        {QStringLiteral("exportKind"), QStringLiteral("full")},
        {QStringLiteral("settings"), settingsToJson(m_settings)},
        {QStringLiteral("profiles"), profArr}
    };
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return writeAtomically(filePath, bytes, outError);
}

bool ConfigStore::exportProfileToFile(const QString& profileIdOrFp, const QString& filePath, QString& outError) const {
    std::shared_lock lock(m_mutex);
    const LayoutProfile* target = nullptr;
    for (const auto& p : m_profiles) {
        if (matchesProfileKey(p, profileIdOrFp)) {
            target = &p;
            break;
        }
    }
    if (!target) {
        outError = QStringLiteral("未找到要导出的目标布局档");
        return false;
    }
    QJsonArray profArr;
    profArr.append(profileToJson(*target));
    QJsonObject root{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("app"), QStringLiteral("DeskMoor")},
        {QStringLiteral("exportKind"), QStringLiteral("single")},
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
    QString sourcePath = m_configPath;
    bool migratedFromLegacy = false;
    if (!QFile::exists(sourcePath)) {
        const QString legacyPath = legacyConfigPathFor(m_configPath);
        if (!legacyPath.isEmpty() && QFile::exists(legacyPath)) {
            sourcePath = legacyPath;
            migratedFromLegacy = true;
        }
    }

    QFile f(sourcePath);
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

    if (migratedFromLegacy) {
        QString ignoredErr;
        saveLocked(ignoredErr);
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
        {QStringLiteral("app"), QStringLiteral("DeskMoor")},
        {QStringLiteral("settings"), settingsToJson(m_settings)},
        {QStringLiteral("profiles"), profArr}
    };
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return writeAtomically(m_configPath, bytes, outError);
}

}  // namespace deskmoor
