#include <utility>
#include <vector>

#include <QLinearGradient>
#include <QQuickWindow>

#include <UI/Presentation/PointOverlayPresentation.h>

#include "CurveLayerItem.h"
#include "CurveGeometryNode.h"
#include "SmoothLineItem.h"

namespace CycleQt {
namespace {

QColor opaqueColour(const Color& colour) {
    return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], 1.f);
}

SmoothLineItem::Stroke nativeStroke(const std::vector<ColorPos>& points, std::size_t start,
                                    std::size_t end, bool uniform) {
    SmoothLineItem::Stroke stroke;
    stroke.cap = Qt::FlatCap;
    stroke.points.reserve(qsizetype(end - start + 1));
    for (std::size_t index = start; index <= end; ++index) {
        stroke.points.append(QPointF(points[index].x, points[index].y));
    }
    if (uniform) {
        stroke.brush = QBrush(opaqueColour(points[start].c));
    } else {
        QLinearGradient gradient(stroke.points.front(), stroke.points.back());
        gradient.setInterpolationMode(QGradient::ComponentInterpolation);
        gradient.setColorAt(0, opaqueColour(points[start].c));
        gradient.setColorAt(1, opaqueColour(points[end].c));
        stroke.brush = QBrush(gradient);
        stroke.primitive = SmoothLineItem::Stroke::Primitive::Line;
    }
    return stroke;
}

std::vector<SmoothLineItem::Stroke> outlineStrokes(const std::vector<ColorPos>& points) {
    std::vector<SmoothLineItem::Stroke> strokes;
    std::size_t start = 0;
    while (start + 1 < points.size()) {
        std::size_t end = start + 1;
        const bool uniform = points[start].c.isSameHueTo(points[end].c);
        if (uniform) {
            while (end + 1 < points.size() && points[start].c.isSameHueTo(points[end + 1].c)) {
                ++end;
            }
        }
        strokes.push_back(nativeStroke(points, start, end, uniform));
        start = end;
    }
    return strokes;
}

}

CurveLayerItem::CurveLayerItem(QQuickItem* parent, Outline outline, UploadCounter uploads) :
        QQuickItem (parent)
    ,   m_uploads  (std::move(uploads)) {
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
    if (outline == Outline::Antialiased) {
        m_smooth = new SmoothLineItem(this);
    }
}

void CurveLayerItem::publish(std::shared_ptr<const CurvePresentation::Product> product) {
    if (m_product == product) {
        return;
    }
    m_product = std::move(product);
    prepareOutline();
    update();
}

void CurveLayerItem::prepareOutline() {
    if (!m_smooth) {
        return;
    }
    const bool smooth = m_product && m_product->positions.size() >= 2;
    m_drawOutline = !smooth;
    m_smooth->publish(smooth ? outlineStrokes(m_product->positions) : std::vector<SmoothLineItem::Stroke> {});
    m_smooth->setVisible(smooth);
    refreshWidth();
}

void CurveLayerItem::setOutlineWidth(float width) {
    if (m_outlineWidth != width) {
        m_outlineWidth = width;
        refreshWidth();
        update();
    }
}

void CurveLayerItem::refreshWidth() {
    if (m_smooth) {
        const float dpr = window() ? float(window()->effectiveDevicePixelRatio()) : 1.f;
        m_smooth->setLineWidth(m_outlineWidth * PointOverlayPresentation::densityScale(dpr) / dpr);
    }
}

void CurveLayerItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_size = next.size();
        if (m_smooth) {
            m_smooth->setSize(next.size());
        }
        update();
    }
}

void CurveLayerItem::itemChange(ItemChange change, const ItemChangeData& data) {
    QQuickItem::itemChange(change, data);
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange) {
        refreshWidth();
        update();
    }
}

QSGNode* CurveLayerItem::updatePaintNode(QSGNode* previous, UpdatePaintNodeData*) {
    if (!m_product || m_product->positions.size() < 2 || m_size.isEmpty()) {
        delete previous;
        return nullptr;
    }
    auto* node = static_cast<CurveGeometryNode*>(previous);
    if (node && node->drawsOutline() != m_drawOutline) {
        delete node;
        node = nullptr;
    }
    if (!node) {
        node = new CurveGeometryNode(m_drawOutline);
    }
    if (node->synchronize(m_product, m_size) && m_uploads) {
        m_uploads->fetch_add(1, std::memory_order_relaxed);
    }
    return node;
}

}
