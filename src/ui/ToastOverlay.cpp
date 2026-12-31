#include "ToastOverlay.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>

namespace desklock::ui {

ToastOverlay::ToastOverlay(QWidget* parent)
    : QWidget(parent) {
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    hide();

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(16, 9, 16, 9);
    m_label = new QLabel(this);
    m_label->setStyleSheet(QStringLiteral("font-size: 12.5px; font-weight: 600; color: #0F172A; background: transparent;"));
    layout->addWidget(m_label);

    m_hideTimer.setSingleShot(true);
    connect(&m_hideTimer, &QTimer::timeout, this, &QWidget::hide);
}

void ToastOverlay::showMessage(const QString& text, bool isWarning, int durationMs) {
    m_isWarning = isWarning;
    m_label->setText(text);
    m_label->setStyleSheet(isWarning
        ? QStringLiteral("font-size: 12.5px; font-weight: 600; color: #9A3412; background: transparent;")
        : QStringLiteral("font-size: 12.5px; font-weight: 600; color: #0F172A; background: transparent;"));
    adjustSize();
    if (parentWidget()) {
        const int x = (parentWidget()->width() - width()) / 2;
        const int y = parentWidget()->height() - height() - 22;
        move(qMax(12, x), qMax(12, y));
    }
    raise();
    show();
    update();
    m_hideTimer.start(durationMs);
}

void ToastOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QRectF r = rect().adjusted(1, 1, -1, -1);
    p.setBrush(m_isWarning ? QColor(255, 247, 237, 245) : QColor(255, 255, 255, 242));
    p.setPen(QPen(m_isWarning ? QColor(253, 186, 116) : QColor(191, 219, 254), 1.2));
    p.drawRoundedRect(r, 12, 12);
}

}  // namespace desklock::ui
