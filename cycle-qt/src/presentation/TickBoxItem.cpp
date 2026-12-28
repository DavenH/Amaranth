#include <QPainter>

#include <UI/Presentation/TickBoxPresentation.h>

#include "TickBoxItem.h"

namespace CycleQt {

TickBoxItem::TickBoxItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
}

void TickBoxItem::setTickBounds(const QRectF& bounds) {
    if (m_tickBounds != bounds) {
        m_tickBounds = bounds;
        update();
        Q_EMIT styleChanged();
    }
}

void TickBoxItem::setTicked(bool ticked) {
    if (m_ticked != ticked) {
        m_ticked = ticked;
        update();
        Q_EMIT styleChanged();
    }
}

void TickBoxItem::paint(QPainter* painter) {
    if (m_tickBounds.isEmpty()) {
        return;
    }
    const auto frame = TickBoxPresentation::frame({ float(m_tickBounds.x()), float(m_tickBounds.y()),
            float(m_tickBounds.width()), float(m_tickBounds.height()) });
    const auto ink = QColor::fromRgba(frame.ink.getARGB());
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(ink, frame.thickness));
    painter->setBrush(Qt::NoBrush);
    painter->drawRoundedRect(QRectF(frame.outline.getX(), frame.outline.getY(),
            frame.outline.getWidth(), frame.outline.getHeight()), frame.radius, frame.radius);
    if (m_ticked) {
        painter->fillRect(QRect(frame.fill.getX(), frame.fill.getY(), frame.fill.getWidth(), frame.fill.getHeight()), ink);
    }
}

}
