#include "LayoutMinimapWidget.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

namespace desklock::ui {

LayoutMinimapWidget::LayoutMinimapWidget(QWidget* parent)
    : QWidget(parent) {
    setMouseTracking(true);
    setMinimumSize(360, 220);
}

void LayoutMinimapWidget::setProfile(const std::optional<desklock::LayoutProfile>& profile, bool isLiveMatch) {
    m_profile = profile;
    m_isLiveMatch = isLiveMatch;
    m_hoverIndex = -1;
    rebuildTiles();
    update();
}

void LayoutMinimapWidget::setLivePreviewIcons(const QVector<desklock::DesktopIconItem>& icons,
                                              const QRect& workRect,
                                              int width,
                                              int height) {
    desklock::LayoutProfile tmp;
    tmp.fingerprint = QStringLiteral("LIVE");
    tmp.primaryWidth = width;
    tmp.primaryHeight = height;
    tmp.workRect = workRect;
    tmp.icons = icons;
    setProfile(tmp, true);
}

QRectF LayoutMinimapWidget::computeCanvasRect() const {
    const QRectF bounds = rect().adjusted(10, 10, -10, -10);
    if (!m_profile.has_value() || m_profile->primaryWidth <= 0 || m_profile->primaryHeight <= 0) {
        return bounds;
    }
    const qreal targetAspect = static_cast<qreal>(m_profile->primaryWidth) / static_cast<qreal>(m_profile->primaryHeight);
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
    if (!m_profile.has_value()) {
        return;
    }
    const QRectF canvas = computeCanvasRect();
    const qreal refW = m_profile->primaryWidth > 0 ? m_profile->primaryWidth : 1920.0;
    const qreal refH = m_profile->primaryHeight > 0 ? m_profile->primaryHeight : 1080.0;
    const qreal originX = m_profile->workRect.isValid() ? m_profile->workRect.left() : 0.0;
    const qreal originY = m_profile->workRect.isValid() ? m_profile->workRect.top() : 0.0;

    const qreal tileW = qBound(10.0, canvas.width() * 0.038, 22.0);
    const qreal tileH = qBound(12.0, canvas.height() * 0.056, 28.0);

    m_tiles.reserve(m_profile->icons.size());
    for (const auto& icon : m_profile->icons) {
        const qreal nx = (icon.pos.x() - originX) / refW;
        const qreal ny = (icon.pos.y() - originY) / refH;
        const qreal cx = canvas.left() + qBound(0.01, nx, 0.96) * canvas.width();
        const qreal cy = canvas.top() + qBound(0.02, ny, 0.92) * canvas.height();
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
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("当前屏幕尚无已保存布局\n点击上方「保存当前布局」即可锁定图标位置"));
        return;
    }

    const QRectF canvas = computeCanvasRect();
    if (m_tiles.size() != m_profile->icons.size()) {
        rebuildTiles();
    }

    // 液态玻璃桌面背景画布
    QLinearGradient bg(canvas.topLeft(), canvas.bottomRight());
    bg.setColorAt(0.0, QColor(235, 244, 255));
    bg.setColorAt(0.5, QColor(243, 248, 255));
    bg.setColorAt(1.0, QColor(226, 239, 253));
    p.setBrush(bg);
    p.setPen(QPen(m_isLiveMatch ? QColor(59, 130, 246, 180) : QColor(186, 206, 232), 1.4));
    p.drawRoundedRect(canvas, 12, 12);

    // 底部模拟任务栏
    const qreal barH = qMax(8.0, canvas.height() * 0.048);
    QRectF taskbar(canvas.left() + 6, canvas.bottom() - barH - 4, canvas.width() - 12, barH);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 190));
    p.drawRoundedRect(taskbar, 4, 4);

    // 绘制图标方块
    for (int i = 0; i < m_tiles.size(); ++i) {
        const auto& tile = m_tiles[i];
        const bool hovered = (i == m_hoverIndex);
        QColor fill = tile.icon.isFolder ? QColor(245, 158, 11, hovered ? 255 : 215)
                                         : QColor(37, 99, 235, hovered ? 255 : 205);
        QColor border = hovered ? QColor(15, 23, 42) : QColor(255, 255, 255, 220);
        p.setBrush(fill);
        p.setPen(QPen(border, hovered ? 1.6 : 1.0));
        p.drawRoundedRect(tile.rect, 4, 4);
    }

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

}  // namespace desklock::ui
