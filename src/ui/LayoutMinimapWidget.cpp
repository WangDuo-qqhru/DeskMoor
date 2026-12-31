#include "LayoutMinimapWidget.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

namespace deskmoor::ui {

LayoutMinimapWidget::LayoutMinimapWidget(QWidget* parent)
    : QWidget(parent) {
    setMouseTracking(true);
    setMinimumSize(360, 220);
}

void LayoutMinimapWidget::setProfile(const std::optional<deskmoor::LayoutProfile>& profile, bool isLiveMatch) {
    m_profile = profile;
    m_isLiveMatch = isLiveMatch;
    m_hoverIndex = -1;
    rebuildTiles();
    update();
}

void LayoutMinimapWidget::setLivePreviewIcons(const QVector<deskmoor::DesktopIconItem>& icons,
                                              const QRect& workRect,
                                              int width,
                                              int height) {
    deskmoor::LayoutProfile tmp;
    tmp.fingerprint = QStringLiteral("LIVE");
    tmp.primaryWidth = width;
    tmp.primaryHeight = height;
    tmp.workRect = workRect;
    tmp.icons = icons;
    setProfile(tmp, true);
}

QRectF LayoutMinimapWidget::computeLogicalSceneRect() const {
    if (!m_profile.has_value()) {
        return QRectF(0, 0, 1920, 1080);
    }
    const qreal originX = m_profile->workRect.isValid() ? m_profile->workRect.left() : 0.0;
    const qreal originY = m_profile->workRect.isValid() ? m_profile->workRect.top() : 0.0;
    const qreal pw = m_profile->primaryWidth > 0 ? m_profile->primaryWidth : 1920.0;
    const qreal ph = m_profile->primaryHeight > 0 ? m_profile->primaryHeight : 1080.0;
    QRectF primaryRect(originX, originY, pw, ph);
    QRectF total = primaryRect;

    for (const auto& icon : m_profile->icons) {
        const QRectF iconBox(icon.pos.x(), icon.pos.y(), 110.0, 110.0);
        total = total.united(iconBox);
    }
    return total;
}

QRectF LayoutMinimapWidget::computeCanvasRect() const {
    const QRectF bounds = rect().adjusted(10, 10, -10, -10);
    if (!m_profile.has_value()) {
        return bounds;
    }
    const QRectF scene = computeLogicalSceneRect();
    if (scene.width() <= 0 || scene.height() <= 0) {
        return bounds;
    }
    const qreal targetAspect = scene.width() / scene.height();
    qreal w = bounds.width();
    qreal h = w / targetAspect;
    if (h > bounds.height()) {
        h = bounds.height();
        w = h * targetAspect;
    }
    const qreal x = bounds.left() + (bounds.width() - w) / 2.0;
    const qreal y = bounds.top() + (bounds.height() - h) / 2.0;
    return QRectF(x, y, w, h);
}

void LayoutMinimapWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    rebuildTiles();
}

void LayoutMinimapWidget::rebuildTiles() {
    m_tiles.clear();
    m_hasExtendedIcons = false;
    if (!m_profile.has_value()) {
        return;
    }
    const qreal originX = m_profile->workRect.isValid() ? m_profile->workRect.left() : 0.0;
    const qreal originY = m_profile->workRect.isValid() ? m_profile->workRect.top() : 0.0;
    const qreal pw = m_profile->primaryWidth > 0 ? m_profile->primaryWidth : 1920.0;
    const qreal ph = m_profile->primaryHeight > 0 ? m_profile->primaryHeight : 1080.0;
    m_primarySceneRect = QRectF(originX, originY, pw, ph);
    m_sceneRect = computeLogicalSceneRect();
    m_hasExtendedIcons = (m_sceneRect.width() > pw + 60.0) || (m_sceneRect.height() > ph + 60.0);

    const QRectF canvas = computeCanvasRect();
    const qreal scaleX = canvas.width() / qMax(1.0, m_sceneRect.width());
    const qreal scaleY = canvas.height() / qMax(1.0, m_sceneRect.height());

    const qreal tileW = qBound(10.0, canvas.width() * 0.034, 21.0);
    const qreal tileH = qBound(12.0, canvas.height() * 0.052, 26.0);

    m_tiles.reserve(m_profile->icons.size());
    for (const auto& icon : m_profile->icons) {
        const qreal rawX = canvas.left() + (icon.pos.x() - m_sceneRect.left()) * scaleX;
        const qreal rawY = canvas.top() + (icon.pos.y() - m_sceneRect.top()) * scaleY;
        const qreal cx = qBound(canvas.left() + 4.0, rawX, canvas.right() - tileW - 4.0);
        const qreal cy = qBound(canvas.top() + 4.0, rawY, canvas.bottom() - tileH - 26.0);
        m_tiles.append({QRectF(cx, cy, tileW, tileH), icon});
    }
}

void LayoutMinimapWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (!m_profile.has_value()) {
        p.setPen(QPen(QColor(203, 213, 225), 1, Qt::DashLine));
        p.setBrush(QColor(248, 250, 252, 180));
        p.drawRoundedRect(rect().adjusted(10, 10, -10, -10), 12, 12);
        p.setPen(QColor(100, 116, 139));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("当前屏幕尚无已保存布局\n点击下方「保存当前布局」即可锁定图标位置"));
        return;
    }

    const QRectF canvas = computeCanvasRect();
    if (m_tiles.size() != m_profile->icons.size()) {
        rebuildTiles();
    }

    // 液态玻璃桌面背景画布
    QLinearGradient bg(canvas.topLeft(), canvas.bottomRight());
    bg.setColorAt(0.0, QColor(235, 244, 255));
    bg.setColorAt(0.55, QColor(243, 248, 255));
    bg.setColorAt(1.0, QColor(226, 239, 253));
    p.setBrush(bg);
    p.setPen(QPen(m_isLiveMatch ? QColor(59, 130, 246, 190) : QColor(186, 206, 232), 1.4));
    p.drawRoundedRect(canvas, 12, 12);

    // 极细浅网格参考线
    p.save();
    QPainterPath clipPath;
    clipPath.addRoundedRect(canvas.adjusted(1, 1, -1, -1), 11, 11);
    p.setClipPath(clipPath);
    p.setPen(QPen(QColor(191, 219, 254, 75), 1.0));
    const qreal step = qMax(26.0, canvas.height() / 9.0);
    for (qreal gx = canvas.left() + step; gx < canvas.right(); gx += step) {
        p.drawLine(QPointF(gx, canvas.top()), QPointF(gx, canvas.bottom()));
    }
    for (qreal gy = canvas.top() + step; gy < canvas.bottom(); gy += step) {
        p.drawLine(QPointF(canvas.left(), gy), QPointF(canvas.right(), gy));
    }

    // 扩展双屏虚线分区与角标
    if (m_hasExtendedIcons && m_sceneRect.width() > 0 && m_sceneRect.height() > 0) {
        const qreal scaleX = canvas.width() / m_sceneRect.width();
        const qreal scaleY = canvas.height() / m_sceneRect.height();
        const QRectF priCanvas(
            canvas.left() + (m_primarySceneRect.left() - m_sceneRect.left()) * scaleX,
            canvas.top() + (m_primarySceneRect.top() - m_sceneRect.top()) * scaleY,
            m_primarySceneRect.width() * scaleX,
            m_primarySceneRect.height() * scaleY);

        p.setBrush(QColor(255, 255, 255, 55));
        p.setPen(QPen(QColor(59, 130, 246, 150), 1.2, Qt::DashLine));
        p.drawRoundedRect(priCanvas.adjusted(2, 2, -2, -2), 8, 8);
    }
    p.restore();

    // 底部模拟任务栏（将模式提示与图例融入任务栏，避免遮挡桌面图标）
    const qreal barH = qMax(18.0, canvas.height() * 0.068);
    QRectF taskbar(canvas.left() + 6, canvas.bottom() - barH - 4, canvas.width() - 12, barH);
    p.setPen(QPen(QColor(203, 217, 236, 175), 0.9));
    p.setBrush(QColor(255, 255, 255, 220));
    p.drawRoundedRect(taskbar, 6, 6);

    if (m_hasExtendedIcons) {
        QFont tagFont = font();
        tagFont.setPointSizeF(qMax(7.5, tagFont.pointSizeF() - 1.5));
        tagFont.setWeight(QFont::DemiBold);
        p.setFont(tagFont);
        p.setPen(QColor(37, 99, 235, 200));
        p.drawText(taskbar.adjusted(10, 0, -130, 0),
                   Qt::AlignVCenter | Qt::AlignLeft,
                   QStringLiteral("虚线框：主屏  |  外侧：扩展副屏"));
    }

    // 绘制图标方块（文件夹带小折耳，文件带折角）
    for (int i = 0; i < m_tiles.size(); ++i) {
        const auto& tile = m_tiles[i];
        const bool hovered = (i == m_hoverIndex);
        const QRectF r = tile.rect;
        if (tile.icon.isFolder) {
            QColor fill(245, 158, 11, hovered ? 255 : 220);
            QColor border = hovered ? QColor(15, 23, 42) : QColor(255, 255, 255, 230);
            p.setBrush(fill);
            p.setPen(QPen(border, hovered ? 1.6 : 1.0));
            const QRectF tab(r.left() + 1.0, r.top() - 1.5, r.width() * 0.46, 4.0);
            p.drawRoundedRect(tab, 1.5, 1.5);
            p.drawRoundedRect(r.adjusted(0, 1.5, 0, 0), 3.5, 3.5);
        } else {
            QColor fill(37, 99, 235, hovered ? 255 : 210);
            QColor border = hovered ? QColor(15, 23, 42) : QColor(255, 255, 255, 230);
            p.setBrush(fill);
            p.setPen(QPen(border, hovered ? 1.6 : 1.0));
            p.drawRoundedRect(r, 3.5, 3.5);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 145));
            p.drawRoundedRect(QRectF(r.right() - 5.5, r.top() + 2.0, 3.5, 3.5), 1.0, 1.0);
        }
    }

    // 任务栏右侧图例
    QFont legendFont = font();
    legendFont.setPointSizeF(qMax(7.5, legendFont.pointSizeF() - 1.5));
    p.setFont(legendFont);
    const QRectF legendRect(taskbar.right() - 122, taskbar.top(), 116, taskbar.height());
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(245, 158, 11));
    p.drawRoundedRect(QRectF(legendRect.left() + 6, legendRect.center().y() - 4, 8, 8), 2, 2);
    p.setBrush(QColor(37, 99, 235));
    p.drawRoundedRect(QRectF(legendRect.left() + 62, legendRect.center().y() - 4, 8, 8), 2, 2);
    p.setPen(QColor(71, 85, 105));
    p.drawText(QRectF(legendRect.left() + 18, legendRect.top(), 42, legendRect.height()),
               Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("文件夹"));
    p.drawText(QRectF(legendRect.left() + 74, legendRect.top(), 40, legendRect.height()),
               Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("文件"));

    if (m_hoverIndex >= 0 && m_hoverIndex < m_tiles.size()) {
        const auto& hovered = m_tiles[m_hoverIndex];
        const QString tip = QStringLiteral("%1 (%2, %3)")
                                .arg(hovered.icon.displayName)
                                .arg(hovered.icon.pos.x())
                                .arg(hovered.icon.pos.y());
        QFontMetrics fm(font());
        const QRect textRect = fm.boundingRect(tip).adjusted(-10, -5, 10, 5);
        QRectF pill(canvas.left() + 10, canvas.top() + 10, textRect.width(), textRect.height());
        p.setBrush(QColor(255, 255, 255, 240));
        p.setPen(QPen(QColor(191, 219, 254), 1.0));
        p.drawRoundedRect(pill, 8, 8);
        p.setPen(QColor(15, 23, 42));
        p.drawText(pill, Qt::AlignCenter, tip);
    }
}

void LayoutMinimapWidget::mouseMoveEvent(QMouseEvent* event) {
    int found = -1;
    const QPointF pt = event->position();
    for (int i = m_tiles.size() - 1; i >= 0; --i) {
        if (m_tiles[i].rect.adjusted(-3, -3, 3, 3).contains(pt)) {
            found = i;
            break;
        }
    }
    if (found != m_hoverIndex) {
        m_hoverIndex = found;
        update();
        if (found >= 0) {
            const auto& icon = m_tiles[found].icon;
            QToolTip::showText(
                event->globalPosition().toPoint(),
                QStringLiteral("%1\n坐标: (%2, %3)").arg(icon.displayName).arg(icon.pos.x()).arg(icon.pos.y()),
                this);
        } else {
            QToolTip::hideText();
        }
    }
}

void LayoutMinimapWidget::leaveEvent(QEvent*) {
    if (m_hoverIndex != -1) {
        m_hoverIndex = -1;
        update();
    }
}

}  // namespace deskmoor::ui
