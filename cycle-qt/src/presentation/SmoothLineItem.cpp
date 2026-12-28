#include <utility>

#include <QPainter>

#include "SmoothLineItem.h"

namespace CycleQt {

SmoothLineItem::SmoothLineItem(QQuickItem* parent) :
        ObservedPaintedItem (parent, "SmoothLineItem") {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void SmoothLineItem::publish(std::vector<Stroke> strokes, float width, bool smoothing) {
    m_strokes = std::move(strokes);
    m_width = width;
    m_smoothing = smoothing;
    update();
}

void SmoothLineItem::setLineWidth(float width) {
    if (m_width != width) {
        m_width = width;
        update();
    }
}

void SmoothLineItem::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::Antialiasing, m_smoothing);
    for (const auto& stroke : m_strokes) {
        QPen pen(stroke.brush, m_width);
        pen.setCapStyle(stroke.cap);
        painter->setPen(pen);
        if (stroke.primitive == Stroke::Primitive::Strip) {
            painter->drawPolyline(stroke.points);
        } else if (stroke.points.size() >= 2) {
            painter->drawLine(stroke.points.front(), stroke.points.back());
        }
    }
}

}
