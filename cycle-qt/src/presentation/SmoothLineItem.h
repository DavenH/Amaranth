#pragma once

#include <vector>

#include <QBrush>
#include <QPolygonF>

#include "ObservedPaintedItem.h"

namespace CycleQt {

// Literal native strokes. Callers supply projected positions and Qt pen width;
// this leaf owns coverage and texture lifecycle, with no domain/density policy.
class SmoothLineItem : public ObservedPaintedItem {
public:
    struct Stroke {
        enum class Primitive { Strip, Line };

        QPolygonF points;
        QBrush brush;
        Primitive primitive { Primitive::Strip };
        Qt::PenCapStyle cap { Qt::SquareCap };
    };

    explicit SmoothLineItem(QQuickItem* parent = nullptr);
    void publish(std::vector<Stroke> strokes, float width = 1.f, bool smoothing = true);
    void setLineWidth(float width);
    void paint(QPainter* painter) override;

private:
    float m_width { 1.f };
    bool m_smoothing { true };
    std::vector<Stroke> m_strokes;
};

}
