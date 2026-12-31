#include "GlassStyle.h"

#include <windows.h>
#include <dwmapi.h>

#include <QColor>
#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QProxyStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>

namespace desklock::ui {

namespace {

class DeskLockLightStyle final : public QProxyStyle {
public:
    explicit DeskLockLightStyle(QStyle* baseStyle)
        : QProxyStyle(baseStyle) {}

    void drawPrimitive(PrimitiveElement element,
                       const QStyleOption* option,
                       QPainter* painter,
                       const QWidget* widget) const override {
        if (element == PE_IndicatorCheckBox && option) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            const QRectF box = QRectF(option->rect).adjusted(1.5, 1.5, -1.5, -1.5);
            const bool checked = (option->state & State_On);
            const bool hover = (option->state & State_MouseOver);
            const bool enabled = (option->state & State_Enabled);

            if (checked) {
                painter->setBrush(enabled ? QColor(37, 99, 235) : QColor(147, 197, 253));
                painter->setPen(QPen(enabled ? QColor(29, 78, 216) : QColor(147, 197, 253), 1.2));
            } else {
                painter->setBrush(enabled ? QColor(255, 255, 255) : QColor(241, 245, 249));
                painter->setPen(QPen(hover && enabled ? QColor(59, 130, 246) : QColor(148, 163, 184), 1.3));
            }
            painter->drawRoundedRect(box, 4.5, 4.5);

            if (checked) {
                QPainterPath check;
                const qreal l = box.left();
                const qreal t = box.top();
                const qreal w = box.width();
                const qreal h = box.height();
                check.moveTo(l + w * 0.22, t + h * 0.52);
                check.lineTo(l + w * 0.43, t + h * 0.73);
                check.lineTo(l + w * 0.78, t + h * 0.28);
                QPen tickPen(Qt::white, qMax(1.8, w * 0.14), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                painter->setPen(tickPen);
                painter->setBrush(Qt::NoBrush);
                painter->drawPath(check);
            }
            painter->restore();
            return;
        }

        if (element == PE_IndicatorArrowDown && option) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            const QRectF r = QRectF(option->rect);
            const qreal cx = r.center().x();
            const qreal cy = r.center().y();
            const qreal hw = qMin(4.5, r.width() * 0.26);
            const qreal hh = qMin(2.6, r.height() * 0.18);
            QPainterPath arrow;
            arrow.moveTo(cx - hw, cy - hh);
            arrow.lineTo(cx, cy + hh);
            arrow.lineTo(cx + hw, cy - hh);
            const bool enabled = (option->state & State_Enabled);
            QPen arrowPen(enabled ? QColor(71, 85, 105) : QColor(148, 163, 184), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(arrowPen);
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(arrow);
            painter->restore();
            return;
        }

        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

}  // namespace

void applyGlobalLightStyle(QApplication& app) {
    app.setStyle(new DeskLockLightStyle(QStyleFactory::create(QStringLiteral("Fusion"))));
    if (auto* hints = QGuiApplication::styleHints()) {
        hints->setColorScheme(Qt::ColorScheme::Light);
    }

    QFont baseFont(QStringLiteral("Microsoft YaHei UI"), 9);
    baseFont.setHintingPreference(QFont::PreferNoHinting);
    app.setFont(baseFont);

    QPalette pal;
    pal.setColor(QPalette::Window, QColor(244, 247, 252));
    pal.setColor(QPalette::WindowText, QColor(24, 34, 48));
    pal.setColor(QPalette::Base, QColor(255, 255, 255));
    pal.setColor(QPalette::AlternateBase, QColor(246, 249, 254));
    pal.setColor(QPalette::ToolTipBase, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipText, QColor(24, 34, 48));
    pal.setColor(QPalette::Text, QColor(24, 34, 48));
    pal.setColor(QPalette::Button, QColor(255, 255, 255));
    pal.setColor(QPalette::ButtonText, QColor(24, 34, 48));
    pal.setColor(QPalette::BrightText, Qt::white);
    pal.setColor(QPalette::Highlight, QColor(37, 99, 235));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::PlaceholderText, QColor(125, 141, 161));
    pal.setColor(QPalette::Mid, QColor(214, 224, 238));
    pal.setColor(QPalette::Dark, QColor(180, 194, 214));
    pal.setColor(QPalette::Light, Qt::white);
    app.setPalette(pal);

    const QString qss = QStringLiteral(R"(
QWidget {
    color: #182230;
    font-family: "Microsoft YaHei UI", "Segoe UI", sans-serif;
}
QMainWindow, QDialog {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
        stop:0 #F5F8FD, stop:0.55 #EEF4FC, stop:1 #F6F9FE);
}
QFrame#GlassCard {
    background-color: rgba(255, 255, 255, 230);
    border: 1px solid rgba(203, 217, 236, 210);
    border-radius: 14px;
}
QFrame#SubtleCard {
    background-color: rgba(248, 251, 255, 220);
    border: 1px solid rgba(214, 226, 242, 200);
    border-radius: 12px;
}
QFrame#WarnBanner {
    background-color: #FFFBEB;
    border: 1px solid #FDE68A;
    border-radius: 10px;
}
QLabel#TitleText {
    font-size: 17px;
    font-weight: 700;
    color: #0F172A;
}
QLabel#SectionTitle {
    font-size: 13px;
    font-weight: 600;
    color: #1E293B;
}
QLabel#MutedText {
    font-size: 12px;
    color: #64748B;
}
QLabel#BadgeChip {
    background-color: #E8F1FF;
    color: #1D4ED8;
    border: 1px solid #BFDBFE;
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#VersionChip {
    background-color: #F1F5F9;
    color: #475569;
    border: 1px solid #CBD5E1;
    border-radius: 8px;
    padding: 2px 7px;
    font-size: 11px;
    font-weight: 600;
}
QLabel#CountBadge {
    background-color: #EFF6FF;
    color: #2563EB;
    border: 1px solid #BFDBFE;
    border-radius: 9px;
    padding: 2px 8px;
    font-size: 11.5px;
    font-weight: 600;
}
QLabel#IconCountChip {
    background-color: #F8FAFC;
    color: #475569;
    border: 1px solid #DCE6F4;
    border-radius: 10px;
    padding: 4px 10px;
    font-size: 12px;
    font-weight: 500;
}
QLabel#StatusOnlineChip {
    background-color: #ECFDF5;
    color: #047857;
    border: 1px solid #A7F3D0;
    border-radius: 10px;
    padding: 4px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#StatusPausedChip {
    background-color: #F1F5F9;
    color: #475569;
    border: 1px solid #CBD5E1;
    border-radius: 10px;
    padding: 4px 10px;
    font-size: 12px;
    font-weight: 600;
}
QPushButton {
    background-color: rgba(255, 255, 255, 240);
    border: 1px solid #CBD8EA;
    border-radius: 9px;
    padding: 7px 14px;
    font-size: 12.5px;
    font-weight: 500;
    color: #1E293B;
}
QPushButton:hover {
    background-color: #F8FBFF;
    border-color: #93C5FD;
}
QPushButton:pressed {
    background-color: #EFF6FF;
}
QPushButton:disabled {
    background-color: #F1F5F9;
    color: #94A3B8;
    border-color: #E2E8F0;
}
QPushButton#ToolBtn {
    background-color: rgba(255, 255, 255, 245);
    border: 1px solid #CBD8EA;
    border-radius: 8px;
    padding: 6px 10px;
    min-height: 20px;
    font-size: 12px;
    font-weight: 500;
    color: #1E293B;
}
QPushButton#ToolBtn:hover {
    background-color: #F4F8FF;
    border-color: #93C5FD;
    color: #1D4ED8;
}
QPushButton#ToolBtn:pressed {
    background-color: #E8F1FF;
}
QPushButton#ToolBtn::menu-indicator {
    image: none;
    width: 0px;
}
QPushButton#PrimaryBtn {
    background-color: #2563EB;
    border: 1px solid #1D4ED8;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#PrimaryBtn:hover {
    background-color: #1D4ED8;
}
QPushButton#PrimaryBtn:pressed {
    background-color: #1E40AF;
}
QPushButton#SecondaryPrimaryBtn {
    background-color: #EFF6FF;
    border: 1px solid #93C5FD;
    color: #1D4ED8;
    font-weight: 600;
}
QPushButton#SecondaryPrimaryBtn:hover {
    background-color: #DBEAFE;
    border-color: #60A5FA;
}
QPushButton#SecondaryPrimaryBtn:disabled {
    background-color: #F1F5F9;
    color: #94A3B8;
    border-color: #E2E8F0;
}
QFrame#SegmentGroup {
    background-color: #EEF3FA;
    border: 1px solid #D5E1F0;
    border-radius: 10px;
}
QPushButton#SegBtn {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 7px;
    padding: 5px 14px;
    font-size: 12px;
    font-weight: 500;
    color: #475569;
}
QPushButton#SegBtn:hover:!checked {
    color: #1E293B;
    background-color: rgba(255, 255, 255, 130);
}
QPushButton#SegBtn:checked {
    background-color: #FFFFFF;
    border: 1px solid #BFDBFE;
    color: #1D4ED8;
    font-weight: 600;
}
QPushButton#ApplyPendingBtn {
    background-color: #EA580C;
    border: 1px solid #C2410C;
    color: #FFFFFF;
    font-weight: 700;
}
QPushButton#ApplyPendingBtn:hover {
    background-color: #C2410C;
}
QPushButton#DangerBtn {
    background-color: #FFF5F5;
    border: 1px solid #FECACA;
    color: #DC2626;
}
QPushButton#DangerBtn:hover {
    background-color: #FEE2E2;
}
QLineEdit, QComboBox {
    background-color: #FFFFFF;
    border: 1px solid #CBD8EA;
    border-radius: 8px;
    padding: 6px 10px;
    color: #182230;
    selection-background-color: #2563EB;
    selection-color: #FFFFFF;
}
QLineEdit:focus, QComboBox:focus {
    border-color: #3B82F6;
}
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    color: #182230;
    border: 1px solid #CBD8EA;
    border-radius: 8px;
    padding: 4px;
    outline: 0;
    selection-background-color: #E8F1FF;
    selection-color: #1D4ED8;
}
QListWidget, QTableWidget {
    background-color: rgba(255, 255, 255, 235);
    border: 1px solid #DCE6F4;
    border-radius: 10px;
    outline: 0;
    color: #182230;
}
QListWidget::item {
    border-radius: 8px;
    padding: 8px 10px;
    margin: 3px 4px;
}
QListWidget::item:selected {
    background-color: #E8F1FF;
    color: #1E3A8A;
    border: 1px solid #BFDBFE;
}
QListWidget::item:hover:!selected {
    background-color: #F4F8FF;
}
QHeaderView::section {
    background-color: #F8FAFC;
    color: #475569;
    border: none;
    border-bottom: 1px solid #E2E8F0;
    padding: 6px 8px;
    font-weight: 600;
}
QMenu {
    background-color: #FFFFFF;
    color: #182230;
    border: 1px solid #CBD8EA;
    border-radius: 10px;
    padding: 5px;
}
QMenu::item {
    padding: 6px 20px 6px 12px;
    border-radius: 6px;
}
QMenu::item:selected {
    background-color: #E8F1FF;
    color: #1D4ED8;
}
QMenu::separator {
    height: 1px;
    background: #E2E8F0;
    margin: 4px 8px;
}
QToolTip {
    background-color: #FFFFFF;
    color: #182230;
    border: 1px solid #CBD8EA;
    border-radius: 6px;
    padding: 4px 8px;
}
QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #CBD5E1;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover {
    background: #94A3B8;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QCheckBox {
    spacing: 8px;
    color: #1E293B;
}
)");
    app.setStyleSheet(qss);
}

void applyDwmLightRoundedWindow(QWidget* window) {
    if (!window) {
        return;
    }
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) {
        return;
    }
    const BOOL darkMode = FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkMode, sizeof(darkMode));
    const DWORD cornerPref = 2 /* DWMWCP_ROUND */;
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &cornerPref, sizeof(cornerPref));
}

QIcon createDeskLockIcon(int size) {
    if (size == 64) {
        static QIcon cached64;
        if (!cached64.isNull()) {
            return cached64;
        }
        QPixmap pm(64, 64);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        const qreal pad = 64 * 0.06;
        const qreal box = 64 - 2 * pad;
        QLinearGradient bg(pad, pad, 64 - pad, 64 - pad);
        bg.setColorAt(0.0, QColor(59, 130, 246));
        bg.setColorAt(1.0, QColor(14, 165, 233));
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(QRectF(pad, pad, box, box), 64 * 0.24, 64 * 0.24);
        p.setBrush(QColor(255, 255, 255, 235));
        const qreal cell = 64 * 0.21;
        const qreal gap = 64 * 0.08;
        const qreal start = (64 - (cell * 2 + gap)) / 2.0;
        const qreal r = 64 * 0.05;
        p.drawRoundedRect(QRectF(start, start, cell, cell), r, r);
        p.drawRoundedRect(QRectF(start + cell + gap, start, cell, cell), r, r);
        p.drawRoundedRect(QRectF(start, start + cell + gap, cell, cell), r, r);
        p.setBrush(QColor(250, 204, 21));
        p.drawRoundedRect(QRectF(start + cell + gap, start + cell + gap, cell, cell), r, r);
        cached64 = QIcon(pm);
        return cached64;
    }

    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal pad = size * 0.06;
    const qreal box = size - 2 * pad;
    QLinearGradient bg(pad, pad, size - pad, size - pad);
    bg.setColorAt(0.0, QColor(59, 130, 246));
    bg.setColorAt(1.0, QColor(14, 165, 233));

    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(pad, pad, box, box), size * 0.24, size * 0.24);

    // 内层桌面网格 2x2 方块示意
    p.setBrush(QColor(255, 255, 255, 235));
    const qreal cell = size * 0.21;
    const qreal gap = size * 0.08;
    const qreal start = (size - (cell * 2 + gap)) / 2.0;
    const qreal r = size * 0.05;
    p.drawRoundedRect(QRectF(start, start, cell, cell), r, r);
    p.drawRoundedRect(QRectF(start + cell + gap, start, cell, cell), r, r);
    p.drawRoundedRect(QRectF(start, start + cell + gap, cell, cell), r, r);

    // 右下角金色锁定小徽章
    p.setBrush(QColor(250, 204, 21));
    p.drawRoundedRect(QRectF(start + cell + gap, start + cell + gap, cell, cell), r, r);

    return QIcon(pm);
}

}  // namespace desklock::ui
