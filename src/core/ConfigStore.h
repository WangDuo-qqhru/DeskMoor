#pragma once

#include "Models.h"

#include <QString>
#include <QVector>

#include <optional>
#include <shared_mutex>

namespace desklock {

class ConfigStore {
public:
    explicit ConfigStore(const QString& configPath = QString());

    static QString defaultConfigPath();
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

}  // namespace desklock
