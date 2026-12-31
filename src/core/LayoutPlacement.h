#pragma once

#include "Models.h"

#include <QHash>
#include <QPoint>
#include <QRect>
#include <QVector>

namespace deskmoor {

struct PlacementPlan {
    QHash<QString, QPoint> targetPositions;
    int restoredCount = 0;
    int placedNewCount = 0;
    int skippedCount = 0;
};

PlacementPlan computeLayoutPlacement(const LayoutProfile& savedProfile,
                                     const QVector<DesktopIconItem>& currentIcons,
                                     const QRect& currentWorkRect,
                                     int currentDpi,
                                     NewIconPolicy newIconPolicy,
                                     const QVector<QRect>& allWorkRects = {});

}  // namespace deskmoor
