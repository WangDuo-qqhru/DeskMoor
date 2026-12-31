#pragma once

#include "DesktopBackend.h"

namespace desklock {

class DesktopListViewBackend : public IDesktopBackend {
public:
    QString backendName() const override { return QStringLiteral("SysListView32 Fallback"); }

    bool listIcons(QVector<DesktopIconItem>& outIcons, QString& outError) override;
    bool applyPositions(const QHash<QString, QPoint>& targetPositions,
                        int& outMovedCount,
                        QString& outError) override;
    bool isAutoArrangeEnabled(bool& outEnabled, QString& outError) override;
    bool setAutoArrangeEnabled(bool enabled, QString& outError) override;
};

}  // namespace desklock
