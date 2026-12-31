#pragma once

#include "ConfigStore.h"
#include "DesktopBackend.h"
#include "Models.h"

#include <memory>

namespace desklock {

enum class AutoSaveOutcome {
    NotNeeded = 0,
    SavedNewProfile = 1,
    UpdatedExisting = 2,
    BlockedByAutoArrange = 3,
    Failed = 4
};

class DesktopService {
public:
    DesktopService(ConfigStore& store,
                   std::shared_ptr<IDesktopBackend> primaryBackend = nullptr,
                   std::shared_ptr<IDesktopBackend> fallbackBackend = nullptr);

    static bool hasSignificantLayoutDiff(const QVector<DesktopIconItem>& saved,
                                         const QVector<DesktopIconItem>& current,
                                         int tolerancePx = 2);

    bool listCurrentIcons(QVector<DesktopIconItem>& outIcons, QString& outBackendName, QString& outError);
    bool saveCurrentLayout(const DisplayTopology& topology, const QString& alias, LayoutProfile& outSaved, QString& outError);
    AutoSaveOutcome tryAutoSaveIfChanged(const DisplayTopology& topology,
                                         bool allowNewProfile,
                                         bool allowUpdateExisting,
                                         LayoutProfile& outSaved,
                                         QString& outError);

    RestoreResult restoreLayout(const QString& fingerprint, const DisplayTopology& currentTopology);
    bool canUndoLastRestore() const { return !m_undoSnapshot.isEmpty(); }
    RestoreResult undoLastRestore();

    bool isAutoArrangeEnabled(bool& outEnabled, QString& outError);
    bool disableAutoArrange(QString& outError);

private:
    ConfigStore& m_store;
    std::shared_ptr<IDesktopBackend> m_primary;
    std::shared_ptr<IDesktopBackend> m_fallback;
    QHash<QString, QPoint> m_undoSnapshot;
};

}  // namespace desklock
