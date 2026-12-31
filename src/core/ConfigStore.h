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
    std::optional<LayoutProfile> profileByFingerprint(const QString& fingerprint) const;
    bool upsertProfile(const LayoutProfile& profile, QString& outError, bool preserveBackup = true);
    bool rollbackProfileToPrevious(const QString& fingerprint, LayoutProfile& outRolledBack, QString& outError);
    bool renameProfile(const QString& fingerprint, const QString& newAlias, QString& outError);
    bool removeProfile(const QString& fingerprint, QString& outError);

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
