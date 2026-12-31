#include "LayoutPlacement.h"

#include <QtMath>

namespace desklock {

namespace {

bool collidesWithAny(const QPoint& candidate,
                     const QVector<QPoint>& occupied,
                     int minDistX,
                     int minDistY) {
    for (const QPoint& p : occupied) {
        if (qAbs(candidate.x() - p.x()) < minDistX && qAbs(candidate.y() - p.y()) < minDistY) {
            return true;
        }
    }
    return false;
}

QPoint clampToWorkArea(const QPoint& pos, const QRect& workRect, int marginX, int marginY) {
    if (!workRect.isValid() || workRect.width() <= marginX || workRect.height() <= marginY) {
        return pos;
    }
    const int minX = workRect.left() + 8;
    const int minY = workRect.top() + 8;
    const int maxX = qMax(minX, workRect.right() - marginX);
    const int maxY = qMax(minY, workRect.bottom() - marginY);
    return QPoint(qBound(minX, pos.x(), maxX), qBound(minY, pos.y(), maxY));
}

}  // namespace

PlacementPlan computeLayoutPlacement(const LayoutProfile& savedProfile,
                                     const QVector<DesktopIconItem>& currentIcons,
                                     const QRect& currentWorkRect,
                                     int currentDpi,
                                     NewIconPolicy newIconPolicy) {
    PlacementPlan plan;
    QHash<QString, QPoint> savedById;
    QHash<QString, QPoint> savedByName;
    savedById.reserve(savedProfile.icons.size());
    savedByName.reserve(savedProfile.icons.size());

    for (const auto& icon : savedProfile.icons) {
        if (!icon.id.isEmpty()) {
            savedById.insert(icon.id, icon.pos);
        }
        if (!icon.displayName.isEmpty() && !savedByName.contains(icon.displayName)) {
            savedByName.insert(icon.displayName, icon.pos);
        }
    }

    const double scale = qMax(1.0, static_cast<double>(currentDpi) / 96.0);
    const int cellW = qMax(72, qRound(96.0 * scale));
    const int cellH = qMax(80, qRound(104.0 * scale));
    const int collisionX = qMax(48, qRound(cellW * 0.65));
    const int collisionY = qMax(56, qRound(cellH * 0.65));

    QVector<QPoint> occupied;
    occupied.reserve(currentIcons.size());
    QVector<DesktopIconItem> newIcons;

    for (const auto& cur : currentIcons) {
        auto it = savedById.constFind(cur.id);
        if (it == savedById.constEnd() && !cur.displayName.isEmpty()) {
            it = savedByName.constFind(cur.displayName);
        }
        if (it != savedById.constEnd() && it != savedByName.constEnd()) {
            const QPoint target = clampToWorkArea(it.value(), currentWorkRect, cellW, cellH);
            plan.targetPositions.insert(cur.id, target);
            occupied.append(target);
            ++plan.restoredCount;
        } else {
            newIcons.append(cur);
        }
    }

    for (const auto& item : newIcons) {
        if (newIconPolicy == NewIconPolicy::KeepCurrent) {
            plan.targetPositions.insert(item.id, item.pos);
            occupied.append(item.pos);
            ++plan.skippedCount;
            continue;
        }

        // AvoidOverlap: 先检查当前位置是否已有冲突；无冲突则保持，有冲突则从左上按列扫描空网格
        if (!collidesWithAny(item.pos, occupied, collisionX, collisionY)
            && (!currentWorkRect.isValid() || currentWorkRect.contains(item.pos))) {
            plan.targetPositions.insert(item.id, item.pos);
            occupied.append(item.pos);
            ++plan.placedNewCount;
            continue;
        }

        QPoint chosen = item.pos;
        bool found = false;
        if (currentWorkRect.isValid()) {
            const int startX = currentWorkRect.left() + qRound(16.0 * scale);
            const int startY = currentWorkRect.top() + qRound(16.0 * scale);
            const int maxX = currentWorkRect.right() - cellW + 1;
            const int maxY = currentWorkRect.bottom() - cellH + 1;

            for (int x = startX; x <= maxX && !found; x += cellW) {
                for (int y = startY; y <= maxY; y += cellH) {
                    const QPoint candidate(x, y);
                    if (!collidesWithAny(candidate, occupied, collisionX, collisionY)) {
                        chosen = candidate;
                        found = true;
                        break;
                    }
                }
            }
        }

        plan.targetPositions.insert(item.id, chosen);
        occupied.append(chosen);
        ++plan.placedNewCount;
    }

    return plan;
}

}  // namespace desklock
