#pragma once

#include "Models.h"

#include <QHash>
#include <QString>
#include <QVector>

namespace desklock {

class IDesktopBackend {
public:
    virtual ~IDesktopBackend() = default;

    virtual QString backendName() const = 0;
    virtual bool listIcons(QVector<DesktopIconItem>& outIcons, QString& outError) = 0;
    virtual bool applyPositions(const QHash<QString, QPoint>& targetPositions,
                                int& outMovedCount,
                                QString& outError) = 0;
    virtual bool isAutoArrangeEnabled(bool& outEnabled, QString& outError) = 0;
    virtual bool setAutoArrangeEnabled(bool enabled, QString& outError) = 0;
};

}  // namespace desklock
