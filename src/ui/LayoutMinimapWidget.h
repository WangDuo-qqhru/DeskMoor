#pragma once

#include "core/Models.h"

#include <QWidget>

#include <optional>

namespace deskmoor::ui {

class LayoutMinimapWidget : public QWidget {
    Q_OBJECT

public:
    explicit LayoutMinimapWidget(QWidget* parent = nullptr);

    void setProfile(const std::optional<deskmoor::LayoutProfile>& profile, bool isLiveMatch = false);
    void setLivePreviewIcons(const QVector<deskmoor::DesktopIconItem>& icons,
                             const QRect& workRect,
                             int width,
                             int height);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct RenderedTile {
        QRectF rect;
        deskmoor::DesktopIconItem icon;
    };

    QRectF computeLogicalSceneRect() const;
    QRectF computeCanvasRect() const;
    void rebuildTiles();

    std::optional<deskmoor::LayoutProfile> m_profile;
    bool m_isLiveMatch = false;
    QRectF m_sceneRect;
    QRectF m_primarySceneRect;
    bool m_hasExtendedIcons = false;
    QVector<RenderedTile> m_tiles;
    int m_hoverIndex = -1;
};

}  // namespace deskmoor::ui
