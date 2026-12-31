#include "DesktopService.h"

#include "DesktopComBackend.h"
#include "DesktopListViewBackend.h"
#include "LayoutPlacement.h"

#include <QDateTime>
#include <QtMath>

namespace desklock {

bool DesktopService::hasSignificantLayoutDiff(const QVector<DesktopIconItem>& saved,
                                              const QVector<DesktopIconItem>& current,
                                              int tolerancePx) {
    if (saved.size() != current.size()) {
        return true;
    }
    QHash<QString, QPoint> savedMap;
    savedMap.reserve(saved.size());
    for (const auto& ic : saved) {
        savedMap.insert(ic.id, ic.pos);
    }
    for (const auto& cur : current) {
        auto it = savedMap.constFind(cur.id);
        if (it == savedMap.constEnd()) {
            return true;
        }
        if (qAbs(cur.pos.x() - it.value().x()) > tolerancePx
            || qAbs(cur.pos.y() - it.value().y()) > tolerancePx) {
            return true;
        }
    }
    return false;
}

DesktopService::DesktopService(ConfigStore& store,
                               std::shared_ptr<IDesktopBackend> primaryBackend,
                               std::shared_ptr<IDesktopBackend> fallbackBackend)
    : m_store(store)
    , m_primary(primaryBackend ? std::move(primaryBackend) : std::make_shared<DesktopComBackend>())
    , m_fallback(fallbackBackend ? std::move(fallbackBackend) : std::make_shared<DesktopListViewBackend>()) {
}

bool DesktopService::listCurrentIcons(QVector<DesktopIconItem>& outIcons,
                                      QString& outBackendName,
                                      QString& outError) {
    if (m_primary && m_primary->listIcons(outIcons, outError)) {
        outBackendName = m_primary->backendName();
        return true;
    }
    if (m_fallback) {
        QString fbErr;
        if (m_fallback->listIcons(outIcons, fbErr)) {
            outBackendName = m_fallback->backendName();
            outError.clear();
            return true;
        }
        if (outError.isEmpty()) {
            outError = fbErr;
        } else {
            outError = QStringLiteral("%1；备用引擎：%2").arg(outError, fbErr);
        }
    }
    return false;
}

bool DesktopService::saveCurrentLayout(const DisplayTopology& topology,
                                       const QString& alias,
                                       LayoutProfile& outSaved,
                                       QString& outError) {
    if (!topology.isValid()) {
        outError = QStringLiteral("当前显示器拓扑无效");
        return false;
    }

    QVector<DesktopIconItem> icons;
    QString backendName;
    if (!listCurrentIcons(icons, backendName, outError)) {
        return false;
    }

    const auto existing = m_store.profileByFingerprint(topology.fingerprint);
    LayoutProfile profile;
    profile.fingerprint = topology.fingerprint;
    if (!alias.trimmed().isEmpty()) {
        profile.alias = alias.trimmed();
    } else if (existing.has_value() && !existing->alias.isEmpty()) {
        profile.alias = existing->alias;
    } else {
        profile.alias = topology.readableLabel;
    }
    profile.readableLabel = topology.readableLabel;
    profile.savedAtIso = QDateTime::currentDateTime().toString(Qt::ISODate);
    profile.primaryWidth = topology.primaryWidth;
    profile.primaryHeight = topology.primaryHeight;
    profile.primaryDpi = topology.primaryDpi;
    profile.workRect = topology.primaryWorkRect;
    profile.icons = icons;

    if (!m_store.upsertProfile(profile, outError)) {
        return false;
    }
    outSaved = profile;
    return true;
}

AutoSaveOutcome DesktopService::tryAutoSaveIfChanged(const DisplayTopology& topology,
                                                     bool allowNewProfile,
                                                     bool allowUpdateExisting,
                                                     LayoutProfile& outSaved,
                                                     QString& outError) {
    if (!topology.isValid()) {
        outError = QStringLiteral("当前显示器拓扑无效");
        return AutoSaveOutcome::Failed;
    }

    bool autoArrange = false;
    QString aaErr;
    if (isAutoArrangeEnabled(autoArrange, aaErr) && autoArrange) {
        return AutoSaveOutcome::BlockedByAutoArrange;
    }

    QVector<DesktopIconItem> currentIcons;
    QString backendName;
    if (!listCurrentIcons(currentIcons, backendName, outError)) {
        return AutoSaveOutcome::Failed;
    }

    const auto existing = m_store.profileByFingerprint(topology.fingerprint);
    if (!existing.has_value()) {
        if (!allowNewProfile) {
            return AutoSaveOutcome::NotNeeded;
        }
    } else {
        if (!allowUpdateExisting) {
            return AutoSaveOutcome::NotNeeded;
        }
        if (!hasSignificantLayoutDiff(existing->icons, currentIcons, 2)) {
            return AutoSaveOutcome::NotNeeded;
        }
    }

    LayoutProfile profile;
    profile.fingerprint = topology.fingerprint;
    profile.alias = (existing.has_value() && !existing->alias.isEmpty())
        ? existing->alias
        : topology.readableLabel;
    profile.readableLabel = topology.readableLabel;
    profile.savedAtIso = QDateTime::currentDateTime().toString(Qt::ISODate);
    profile.primaryWidth = topology.primaryWidth;
    profile.primaryHeight = topology.primaryHeight;
    profile.primaryDpi = topology.primaryDpi;
    profile.workRect = topology.primaryWorkRect;
    profile.icons = currentIcons;

    if (!m_store.upsertProfile(profile, outError)) {
        return AutoSaveOutcome::Failed;
    }
    outSaved = profile;
    return existing.has_value() ? AutoSaveOutcome::UpdatedExisting : AutoSaveOutcome::SavedNewProfile;
}

RestoreResult DesktopService::restoreLayout(const QString& fingerprint,
                                            const DisplayTopology& currentTopology) {
    RestoreResult res;
    const auto profileOpt = m_store.profileByFingerprint(fingerprint);
    if (!profileOpt.has_value()) {
        res.errorMessage = QStringLiteral("未找到匹配的已保存布局");
        return res;
    }

    QVector<DesktopIconItem> currentIcons;
    QString backendUsed;
    QString err;
    if (!listCurrentIcons(currentIcons, backendUsed, err)) {
        res.errorMessage = err;
        return res;
    }

    // 记录撤销快照（仅保存在内存，不写入磁盘配置，绝不污染已保存布局）
    QHash<QString, QPoint> snapshot;
    snapshot.reserve(currentIcons.size());
    for (const auto& icon : currentIcons) {
        snapshot.insert(icon.id, icon.pos);
    }

    const AppSettings settings = m_store.settings();
    const PlacementPlan plan = computeLayoutPlacement(
        *profileOpt,
        currentIcons,
        currentTopology.primaryWorkRect,
        currentTopology.primaryDpi,
        settings.newIconPolicy);

    int moved = 0;
    bool applied = false;
    if (backendUsed == m_primary->backendName()) {
        applied = m_primary->applyPositions(plan.targetPositions, moved, err);
        if (!applied && m_fallback) {
            QString fbErr;
            applied = m_fallback->applyPositions(plan.targetPositions, moved, fbErr);
            if (applied) {
                backendUsed = m_fallback->backendName();
                err.clear();
            } else {
                err = QStringLiteral("%1；备用引擎：%2").arg(err, fbErr);
            }
        }
    } else if (m_fallback) {
        applied = m_fallback->applyPositions(plan.targetPositions, moved, err);
    }

    if (!applied) {
        res.errorMessage = err;
        return res;
    }

    m_undoSnapshot = std::move(snapshot);
    res.success = true;
    res.restoredCount = plan.restoredCount;
    res.placedNewCount = plan.placedNewCount;
    res.skippedCount = plan.skippedCount;
    res.backendUsed = backendUsed;
    return res;
}

RestoreResult DesktopService::undoLastRestore() {
    RestoreResult res;
    if (m_undoSnapshot.isEmpty()) {
        res.errorMessage = QStringLiteral("暂无可撤销的恢复操作");
        return res;
    }

    int moved = 0;
    QString err;
    if (m_primary && m_primary->applyPositions(m_undoSnapshot, moved, err)) {
        res.success = true;
        res.restoredCount = moved;
        res.backendUsed = m_primary->backendName();
        m_undoSnapshot.clear();
        return res;
    }
    if (m_fallback && m_fallback->applyPositions(m_undoSnapshot, moved, err)) {
        res.success = true;
        res.restoredCount = moved;
        res.backendUsed = m_fallback->backendName();
        m_undoSnapshot.clear();
        return res;
    }
    res.errorMessage = err;
    return res;
}

bool DesktopService::isAutoArrangeEnabled(bool& outEnabled, QString& outError) {
    if (m_primary && m_primary->isAutoArrangeEnabled(outEnabled, outError)) {
        return true;
    }
    if (m_fallback) {
        return m_fallback->isAutoArrangeEnabled(outEnabled, outError);
    }
    return false;
}

bool DesktopService::disableAutoArrange(QString& outError) {
    if (m_primary && m_primary->setAutoArrangeEnabled(false, outError)) {
        return true;
    }
    if (m_fallback) {
        return m_fallback->setAutoArrangeEnabled(false, outError);
    }
    return false;
}

}  // namespace desklock
