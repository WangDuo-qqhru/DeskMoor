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

bool isWithinWorkArea(const QPoint& pos, const QRect& wr, int marginX, int marginY) {
    if (!wr.isValid() || wr.width() <= marginX || wr.height() <= marginY) {
        return false;
    }
    return pos.x() >= wr.left() && pos.x() <= (wr.right() - marginX)
        && pos.y() >= wr.top() && pos.y() <= (wr.bottom() - marginY);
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

bool findFreeGridInWorkArea(const QRect& workRect,
                            double scale,
                            int cellW,
                            int cellH,
                            int collisionX,
                            int collisionY,
                            const QVector<QPoint>& occupied,
                            QPoint& outChosen) {
    if (!workRect.isValid()) {
        return false;
    }
    const int startX = workRect.left() + qRound(16.0 * scale);
    const int startY = workRect.top() + qRound(16.0 * scale);
    const int maxX = workRect.right() - cellW + 1;
    const int maxY = workRect.bottom() - cellH + 1;

    for (int x = startX; x <= maxX; x += cellW) {
        for (int y = startY; y <= maxY; y += cellH) {
            const QPoint candidate(x, y);
            if (!collidesWithAny(candidate, occupied, collisionX, collisionY)) {
                outChosen = candidate;
                return true;
            }
        }
    }
    return false;
}

}  // namespace

PlacementPlan computeLayoutPlacement(const LayoutProfile& savedProfile,
                                     const QVector<DesktopIconItem>& currentIcons,
                                     const QRect& currentWorkRect,
                                     int currentDpi,
                                     NewIconPolicy newIconPolicy,
                                     const QVector<QRect>& allWorkRects) {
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

    QVector<QRect> activeRects = allWorkRects;
    if (activeRects.isEmpty() && currentWorkRect.isValid()) {
        activeRects.append(currentWorkRect);
    }

    const double scale = qMax(1.0, static_cast<double>(currentDpi) / 96.0);
    const int cellW = qMax(72, qRound(96.0 * scale));
    const int cellH = qMax(80, qRound(104.0 * scale));
    const int collisionX = qMax(48, qRound(cellW * 0.65));
    const int collisionY = qMax(56, qRound(cellH * 0.65));

    QVector<QPoint> occupied;
    occupied.reserve(currentIcons.size());
    QVector<DesktopIconItem> newIcons;
    QVector<DesktopIconItem> outOfBoundsSavedIcons;

    for (const auto& cur : currentIcons) {
        bool matched = false;
        QPoint savedPos;

        auto itId = savedById.constFind(cur.id);
        if (itId != savedById.constEnd()) {
            matched = true;
            savedPos = itId.value();
        } else if (!cur.displayName.isEmpty()) {
            auto itName = savedByName.constFind(cur.displayName);
            if (itName != savedByName.constEnd()) {
                matched = true;
                savedPos = itName.value();
            }
        }

        if (!matched) {
            newIcons.append(cur);
            continue;
        }

        bool fitsAnyActiveScreen = activeRects.isEmpty();
        for (const QRect& wr : activeRects) {
            if (isWithinWorkArea(savedPos, wr, cellW, cellH)) {
                fitsAnyActiveScreen = true;
                break;
            }
        }

        if (fitsAnyActiveScreen) {
            plan.targetPositions.insert(cur.id, savedPos);
            occupied.append(savedPos);
            ++plan.restoredCount;
        } else {
            // 例如之前放在副屏，但现在副屏已拔掉：先记下，等主屏其余已占位后找不重叠的空位
            DesktopIconItem movedOffScreen = cur;
            movedOffScreen.pos = savedPos;
            outOfBoundsSavedIcons.append(movedOffScreen);
        }
    }

    for (const auto& item : outOfBoundsSavedIcons) {
        QPoint chosen;
        if (!findFreeGridInWorkArea(currentWorkRect, scale, cellW, cellH, collisionX, collisionY, occupied, chosen)) {
            chosen = clampToWorkArea(item.pos, currentWorkRect, cellW, cellH);
        }
        plan.targetPositions.insert(item.id, chosen);
        occupied.append(chosen);
        ++plan.restoredCount;
    }

    for (const auto& item : newIcons) {
        if (newIconPolicy == NewIconPolicy::KeepCurrent) {
            plan.targetPositions.insert(item.id, item.pos);
            occupied.append(item.pos);
            ++plan.skippedCount;
            continue;
        }

        bool inActive = activeRects.isEmpty();
        for (const QRect& wr : activeRects) {
            if (wr.contains(item.pos)) {
                inActive = true;
                break;
            }
        }
        if (!collidesWithAny(item.pos, occupied, collisionX, collisionY) && inActive) {
            plan.targetPositions.insert(item.id, item.pos);
            occupied.append(item.pos);
            ++plan.placedNewCount;
            continue;
        }

        QPoint chosen = item.pos;
        findFreeGridInWorkArea(currentWorkRect, scale, cellW, cellH, collisionX, collisionY, occupied, chosen);
        plan.targetPositions.insert(item.id, chosen);
        occupied.append(chosen);
        ++plan.placedNewCount;
    }

    return plan;
}

}  // namespace desklock
