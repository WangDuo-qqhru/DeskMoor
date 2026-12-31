#include "DesktopService.h"

#include "DesktopComBackend.h"
#include "DesktopListViewBackend.h"
#include "LayoutPlacement.h"

#include <QDateTime>
#include <QSet>
#include <QtMath>

namespace deskmoor {

LayoutDiffStats DesktopService::analyzeLayoutDiff(const QVector<DesktopIconItem>& saved,
                                                  const QVector<DesktopIconItem>& current,
                                                  int tolerancePx) {
    LayoutDiffStats stats;
    QHash<QString, QPoint> savedMap;
    savedMap.reserve(saved.size());
    for (const auto& ic : saved) {
        savedMap.insert(ic.id, ic.pos);
    }

    QSet<QString> seenCurrent;
    seenCurrent.reserve(current.size());
    for (const auto& cur : current) {
        seenCurrent.insert(cur.id);
        auto it = savedMap.constFind(cur.id);
        if (it == savedMap.constEnd()) {
            ++stats.addedCount;
        } else {
            ++stats.commonCount;
            if (qAbs(cur.pos.x() - it.value().x()) > tolerancePx
                || qAbs(cur.pos.y() - it.value().y()) > tolerancePx) {
                ++stats.movedCount;
            }
        }
    }

    for (auto it = savedMap.constBegin(); it != savedMap.constEnd(); ++it) {
        if (!seenCurrent.contains(it.key())) {
            ++stats.removedCount;
        }
    }
    return stats;
}

bool DesktopService::hasSignificantLayoutDiff(const QVector<DesktopIconItem>& saved,
                                              const QVector<DesktopIconItem>& current,
                                              int tolerancePx) {
    return analyzeLayoutDiff(saved, current, tolerancePx).hasDiff();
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

    const auto existing = m_store.defaultProfileByFingerprint(topology.fingerprint);
    LayoutProfile profile;
    profile.isCustom = false;
    profile.profileId = QStringLiteral("default::") + topology.fingerprint;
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

bool DesktopService::saveCurrentAsCustom(const DisplayTopology& topology,
                                         const QString& customAlias,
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
    LayoutProfile source;
    source.fingerprint = topology.fingerprint;
    source.readableLabel = topology.readableLabel;
    source.savedAtIso = QDateTime::currentDateTime().toString(Qt::ISODate);
    source.primaryWidth = topology.primaryWidth;
    source.primaryHeight = topology.primaryHeight;
    source.primaryDpi = topology.primaryDpi;
    source.workRect = topology.primaryWorkRect;
    source.icons = icons;

    return m_store.duplicateAsCustomProfile(source, customAlias, outSaved, outError);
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
    // 空保护：explorer.exe 刚重启尚未加载完图标时禁止覆盖保存空布局
    if (currentIcons.isEmpty()) {
        return AutoSaveOutcome::NotNeeded;
    }

    // 永远只操作该屏幕的默认配置，绝不碰用户自定义/导入配置
    const auto existing = m_store.defaultProfileByFingerprint(topology.fingerprint);
    if (!existing.has_value()) {
        if (!allowNewProfile) {
            return AutoSaveOutcome::NotNeeded;
        }
    } else {
        if (!allowUpdateExisting) {
            return AutoSaveOutcome::NotNeeded;
        }
        const LayoutDiffStats diff = analyzeLayoutDiff(existing->icons, currentIcons, 2);
        if (!diff.hasDiff()) {
            return AutoSaveOutcome::NotNeeded;
        }
        if (diff.isMassShuffle()) {
            return AutoSaveOutcome::BlockedByMassChange;
        }
    }

    LayoutProfile profile;
    profile.isCustom = false;
    profile.profileId = QStringLiteral("default::") + topology.fingerprint;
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

RestoreResult DesktopService::restoreLayout(const QString& profileIdOrFingerprint,
                                            const DisplayTopology& currentTopology) {
    RestoreResult res;
    const auto profileOpt = m_store.profileById(profileIdOrFingerprint);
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

    QHash<QString, QPoint> snapshot;
    snapshot.reserve(currentIcons.size());
    for (const auto& icon : currentIcons) {
        snapshot.insert(icon.id, icon.pos);
    }

    QVector<QRect> allWorkRects;
    allWorkRects.reserve(currentTopology.monitors.size());
    for (const auto& m : currentTopology.monitors) {
        if (m.workRect.isValid()) {
            allWorkRects.append(m.workRect);
        } else if (m.monitorRect.isValid()) {
            allWorkRects.append(m.monitorRect);
        }
    }

    const AppSettings settings = m_store.settings();
    const PlacementPlan plan = computeLayoutPlacement(
        *profileOpt,
        currentIcons,
        currentTopology.primaryWorkRect,
        currentTopology.primaryDpi,
        settings.newIconPolicy,
        allWorkRects);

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

bool DesktopService::isDesktopDisordered(const QString& profileIdOrFingerprint, QString& outError) {
    const auto profileOpt = m_store.profileById(profileIdOrFingerprint);
    if (!profileOpt.has_value()) {
        return false;
    }
    QVector<DesktopIconItem> currentIcons;
    QString backendUsed;
    if (!listCurrentIcons(currentIcons, backendUsed, outError) || currentIcons.isEmpty()) {
        return false;
    }
    const LayoutDiffStats diff = analyzeLayoutDiff(profileOpt->icons, currentIcons, 4);
    return diff.movedCount > 0;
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

}  // namespace deskmoor
