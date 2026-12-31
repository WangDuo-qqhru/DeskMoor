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
    Failed = 4,
    BlockedByMassChange = 5
};

struct LayoutDiffStats {
    int commonCount = 0;
    int movedCount = 0;
    int addedCount = 0;
    int removedCount = 0;

    bool hasDiff() const {
        return movedCount > 0 || addedCount > 0 || removedCount > 0;
    }

    // 熔断保护：公共图标中 >= 40% 同时移位，或 >= 8 个且 >= 30% 同时移位，判定为异常大面积乱排
    bool isMassShuffle() const {
        if (commonCount < 6) {
            return false;
        }
        if (movedCount * 100 >= commonCount * 40) {
            return true;
        }
        return movedCount >= 8 && (movedCount * 100 >= commonCount * 30);
    }
};

class DesktopService {
public:
    DesktopService(ConfigStore& store,
                   std::shared_ptr<IDesktopBackend> primaryBackend = nullptr,
                   std::shared_ptr<IDesktopBackend> fallbackBackend = nullptr);

    static LayoutDiffStats analyzeLayoutDiff(const QVector<DesktopIconItem>& saved,
                                             const QVector<DesktopIconItem>& current,
                                             int tolerancePx = 2);
    static bool hasSignificantLayoutDiff(const QVector<DesktopIconItem>& saved,
                                         const QVector<DesktopIconItem>& current,
                                         int tolerancePx = 2);

    bool listCurrentIcons(QVector<DesktopIconItem>& outIcons, QString& outBackendName, QString& outError);
    bool saveCurrentLayout(const DisplayTopology& topology, const QString& alias, LayoutProfile& outSaved, QString& outError);
    bool saveCurrentAsCustom(const DisplayTopology& topology, const QString& customAlias, LayoutProfile& outSaved, QString& outError);
    AutoSaveOutcome tryAutoSaveIfChanged(const DisplayTopology& topology,
                                         bool allowNewProfile,
                                         bool allowUpdateExisting,
                                         LayoutProfile& outSaved,
                                         QString& outError);

    RestoreResult restoreLayout(const QString& profileIdOrFingerprint, const DisplayTopology& currentTopology);
    bool isDesktopDisordered(const QString& profileIdOrFingerprint, QString& outError);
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
