#pragma once

#include "DesktopBackend.h"

namespace deskmoor {

class DesktopComBackend : public IDesktopBackend {
public:
    QString backendName() const override { return QStringLiteral("IFolderView COM"); }

    bool listIcons(QVector<DesktopIconItem>& outIcons, QString& outError) override;
    bool applyPositions(const QHash<QString, QPoint>& targetPositions,
                        int& outMovedCount,
                        QString& outError) override;
    bool isAutoArrangeEnabled(bool& outEnabled, QString& outError) override;
    bool setAutoArrangeEnabled(bool enabled, QString& outError) override;
};

}  // namespace deskmoor
