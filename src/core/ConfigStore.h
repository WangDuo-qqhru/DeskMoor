#pragma once

#include "Models.h"

#include <QDateTime>
#include <QString>
#include <QVector>

#include <optional>
#include <shared_mutex>

namespace deskmoor {

class ConfigStore {
public:
    explicit ConfigStore(const QString& configPath = QString());

    static QString defaultConfigPath();
    static QString legacyConfigPathFor(const QString& targetConfigPath);
    static QString defaultExportDirectory(const QString& appDirOverride = QString());
    static QString resolveExportDirectory(const AppSettings& settings,
                                          const QString& appDirOverride = QString());
    static bool ensureExportDirectory(const QString& dirPath, QString& outError);
    static QString buildResolutionExportFileName(const LayoutProfile& profile,
                                                 const QDateTime& now = QDateTime::currentDateTime());
    static QString buildAllProfilesExportFileName(const DisplayTopology& currentTopo,
                                                  const QDateTime& now = QDateTime::currentDateTime());
    QString configPath() const { return m_configPath; }

    AppSettings settings() const;
    bool updateSettings(const AppSettings& settings, QString& outError);

    QVector<LayoutProfile> profiles() const;
    std::optional<LayoutProfile> profileById(const QString& profileId) const;
    std::optional<LayoutProfile> defaultProfileByFingerprint(const QString& fingerprint) const;
    std::optional<LayoutProfile> fallbackDefaultByPrimary(int width, int height, int dpi) const;
    std::optional<LayoutProfile> profileByFingerprint(const QString& fingerprint) const;
    bool upsertProfile(const LayoutProfile& profile, QString& outError, bool preserveBackup = true);
    bool duplicateAsCustomProfile(const LayoutProfile& source,
                                  const QString& customAlias,
                                  LayoutProfile& outCreated,
                                  QString& outError);
    bool rollbackProfileToPrevious(const QString& profileIdOrFp, LayoutProfile& outRolledBack, QString& outError);
    bool renameProfile(const QString& profileIdOrFp, const QString& newAlias, QString& outError);
    bool removeProfile(const QString& profileIdOrFp, QString& outError);

    bool exportToFile(const QString& filePath, QString& outError) const;
    bool exportProfileToFile(const QString& profileIdOrFp, const QString& filePath, QString& outError) const;
    bool importFromFile(const QString& filePath, int& outImportedCount, QString& outError);

    bool reload(QString& outError);

private:
    bool loadLocked(QString& outError);
    bool saveLocked(QString& outError) const;

    QString m_configPath;
    mutable std::shared_mutex m_mutex;
    AppSettings m_settings;
    QVector<LayoutProfile> m_profiles;
};

}  // namespace deskmoor
