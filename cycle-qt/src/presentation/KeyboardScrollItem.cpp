#include <QPainter>
#include <QPainterPath>

#include <UI/Presentation/MidiKeyboardPresentation.h>

#include "KeyboardScrollItem.h"

namespace CycleQt {

KeyboardScrollItem::KeyboardScrollItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
}

void KeyboardScrollItem::setUp(bool up) {
    if (m_up != up) {
        m_up = up;
        update();
        Q_EMIT upChanged();
    }
}

void KeyboardScrollItem::setPressed(bool pressed) {
    if (m_pressed != pressed) {
        m_pressed = pressed;
        update();
        Q_EMIT pressedChanged();
    }
}

void KeyboardScrollItem::setHovered(bool hovered) {
    if (m_hovered != hovered) {
        m_hovered = hovered;
        update();
        Q_EMIT hoveredChanged();
    }
}

void KeyboardScrollItem::paint(QPainter* painter) {
    const auto points = MidiKeyboardPresentation::scrollArrow(int(width()), int(height()), m_up);
    QPainterPath arrow;
    arrow.moveTo(points[0].x, points[0].y);
    arrow.lineTo(points[1].x, points[1].y);
    arrow.lineTo(points[2].x, points[2].y);
    arrow.closeSubpath();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->fillRect(boundingRect(), QColor::fromRgba(MidiKeyboardPresentation::scrollBackground().getARGB()));
    painter->fillPath(arrow, QColor::fromRgba(MidiKeyboardPresentation::scrollInk(m_hovered, m_pressed).getARGB()));
    painter->restore();
}

}
