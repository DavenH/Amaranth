#include <QPainter>

#include <UI/Presentation/GuideCurvePresentation.h>

#include "GuideBackgroundItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(const Color& colour) {
    return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
}

void fill(QPainter& painter, const ViewportPresentation::Fill& rect) {
    painter.fillRect(QRectF(QPointF(rect.x1, rect.y1), QPointF(rect.x2, rect.y2)).normalized(), nativeColour(rect.colour));
}

}

GuideBackgroundItem::GuideBackgroundItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    m_view.padding = GuideCurvePresentation::viewport().grid.paddingLeft;
    setAcceptedMouseButtons(Qt::NoButton);
}

void GuideBackgroundItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::presentationChanged, this, &GuideBackgroundItem::synchronizeBackground);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            synchronizeBackground();
            Q_EMIT viewportChanged();
        });
    }
    synchronizeBackground();
    Q_EMIT viewportChanged();
}

QVariantList GuideBackgroundItem::levels() const {
    return { m_view.noise, m_view.dcOffset, m_view.phase };
}

void GuideBackgroundItem::setLevels(const QVariantList& levels) {
    if (levels.size() != 3) {
        return;
    }
    const float noise = levels[0].toFloat();
    const float dcOffset = levels[1].toFloat();
    const float phase = levels[2].toFloat();
    if (m_view.noise == noise && m_view.dcOffset == dcOffset && m_view.phase == phase) {
        return;
    }
    m_view.noise = noise;
    m_view.dcOffset = dcOffset;
    m_view.phase = phase;
    synchronizeBackground();
    Q_EMIT levelsChanged();
}

void GuideBackgroundItem::setPadding(qreal padding) {
    if (m_view.padding == float(padding)) {
        return;
    }
    m_view.padding = float(padding);
    synchronizeBackground();
    Q_EMIT paddingChanged();
}

void GuideBackgroundItem::synchronizeBackground() {
    const auto snapshot = m_viewport ? m_viewport->snapshot() : nullptr;
    m_haveFrame = snapshot != nullptr;
    if (snapshot) {
        const auto& bounds = snapshot->bounds;
        const auto& zoom = snapshot->zoom;
        m_frame = GuideCurveBackgroundPresentation::frame(bounds.width, bounds.height, m_view, [&](float x) {
            return static_cast<int>(ViewportGeometry::scaleX(x, bounds, zoom));
        });
        for (auto& band : m_frame.bands) {
            band.x1 = ViewportGeometry::scaleX(band.x1, bounds, zoom);
            band.x2 = ViewportGeometry::scaleX(band.x2, bounds, zoom);
            band.y1 = ViewportGeometry::scaleY(band.y1, bounds, zoom);
            band.y2 = ViewportGeometry::scaleY(band.y2, bounds, zoom);
        }
    }
    update();
}

void GuideBackgroundItem::paint(QPainter* painter) {
    if (!m_haveFrame) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing, false);
    for (const auto& margin : m_frame.margins) {
        fill(*painter, margin);
    }
    for (const auto& line : m_frame.boundaries) {
        painter->setPen(QPen(nativeColour(line.colour), 1));
        painter->drawLine(QLineF(line.x1, line.y1, line.x2, line.y2));
    }
    for (const auto& band : m_frame.bands) {
        fill(*painter, band);
    }
    painter->restore();
}

}
