#include "GlassStyle.h"

#include <windows.h>
#include <dwmapi.h>

#include <QColor>
#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QStyleFactory>
#include <QStyleHints>

namespace desklock::ui {

void applyGlobalLightStyle(QApplication& app) {
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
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
QLabel#StatusOnlineChip {
    background-color: #ECFDF5;
    color: #047857;
    border: 1px solid #A7F3D0;
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#StatusPausedChip {
    background-color: #F1F5F9;
    color: #475569;
    border: 1px solid #CBD5E1;
    border-radius: 10px;
    padding: 3px 10px;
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
QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 24px;
    border: none;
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
QCheckBox::indicator {
    width: 16px;
    height: 16px;
    border-radius: 5px;
    border: 1px solid #94A3B8;
    background: #FFFFFF;
}
QCheckBox::indicator:checked {
    background: #2563EB;
    border-color: #2563EB;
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
