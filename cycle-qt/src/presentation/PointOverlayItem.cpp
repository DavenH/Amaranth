#include <QPainter>
#include <QQuickWindow>

#include "PointOverlayItem.h"

namespace CycleQt {
namespace {

namespace Presentation = PointOverlayPresentation;

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

QColor nativeColour(const Color& colour) {
    return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
}

QPolygonF project(const Presentation::Points& world, const ViewportGeometry::Bounds& bounds,
                  const ZoomRect& zoom) {
    auto positions = world;
    auto buffers = positions.buffers();
    ViewportGeometry::scaleX(buffers.x, bounds, zoom);
    ViewportGeometry::scaleY(buffers.y, bounds, zoom);
    QPolygonF result;
    result.reserve(positions.size());
    for (int index = 0; index < positions.size(); ++index) {
        result.append(QPointF(positions.x[index], positions.y[index]));
    }
    return result;
}

void drawPoints(QPainter& painter, const QPolygonF& points, float diameter) {
    const qreal radius = diameter * 0.5;
    for (const auto& point : points) {
        painter.drawEllipse(point, radius, radius);
    }
}

}

PointOverlayItem::PointOverlayItem(QQuickItem* parent) :
        ObservedPaintedItem (parent, "PointOverlayItem") {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void PointOverlayItem::setSource(PointOverlaySource* source) {
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    ++m_sourceSerial;
    m_source = source;
    if (m_source) {
        connect(m_source, &PointOverlaySource::changed, this, &PointOverlayItem::synchronizeSource);
        connect(m_source, &QObject::destroyed, this, [this] {
            ++m_sourceSerial;
            m_source = nullptr;
            QPointer<PointOverlayItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    QPointer<PointOverlayItem> alive(this);
    synchronizeSource();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void PointOverlayItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    m_haveProjection = false;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::presentationChanged, this, &PointOverlayItem::projectFrame);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            QPointer<PointOverlayItem> alive(this);
            projectFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    QPointer<PointOverlayItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void PointOverlayItem::setInterceptLine(bool line) {
    if (m_interceptLine == line) {
        return;
    }
    m_interceptLine = line;
    m_haveProjection = false;
    QPointer<PointOverlayItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT interceptLineChanged();
    }
}

void PointOverlayItem::synchronizeSource() {
    const auto serial = m_sourceSerial;
    QPointer<PointOverlayItem> alive(this);
    QPointer<PointOverlaySource> source(m_source);
    std::shared_ptr<const PointOverlayProduct> product;
    if (source) {
        ++m_sourceReads;
        product = source->snapshot();
    }
    if (!alive || serial != m_sourceSerial || source != m_source) {
        return;
    }
    m_product = std::move(product);
    projectFrame();
}

void PointOverlayItem::projectFrame() {
    const auto viewport = m_viewport ? m_viewport->snapshot() : nullptr;
    if (!viewport || !m_product || (!m_product->geometry && (m_interceptLine || !m_product->axePreview))
            || viewport->bounds.width <= 0 || viewport->bounds.height <= 0) {
        m_haveProjection = false;
        m_geometry.reset();
        m_selected.reset();
        m_axePreview.reset();
        m_frame.reset();
        update();
        Q_EMIT frameChanged();
        return;
    }
    const auto& bounds = viewport->bounds;
    const auto& zoom = viewport->zoom;
    const bool viewChanged = !m_haveProjection || !sameBounds(m_bounds, bounds) || !(m_zoom == zoom);
    if (m_interceptLine && !viewChanged && m_geometry == m_product->geometry
            && m_frameVisible == m_product->visible) {
        Q_EMIT frameChanged();
        return;
    }
    const auto axe = m_interceptLine ? std::optional<AxeOverlayPresentation::Line>() : m_product->axePreview;
    const auto selection = m_product->selection;
    const auto selected = selection ? selection->selected : nullptr;
    const auto currentPoint = selection ? selection->current : std::optional<Vertex2>();
    if (!m_interceptLine && !viewChanged && m_geometry == m_product->geometry
            && m_selected == selected && m_current == currentPoint && m_frameVisible == m_product->visible
            && m_framePointSizeScale == m_product->pointSizeScale && m_frameInterceptScale == m_product->interceptScale
            && m_axePreview == axe) {
        Q_EMIT frameChanged();
        return;
    }
    auto frame = m_frame ? std::make_shared<PointOverlayFrame>(*m_frame)
                         : std::make_shared<PointOverlayFrame>();
    if (viewChanged || m_geometry != m_product->geometry) {
        m_geometry = m_product->geometry;
        if (!m_geometry) {
            frame->line.clear();
            frame->intercepts.clear();
            frame->viewable.clear();
        } else if (m_interceptLine) {
            frame->line = project(m_geometry->line, bounds, zoom);
            frame->intercepts.clear();
            frame->viewable.clear();
        } else {
            frame->intercepts = project(m_geometry->intercepts, bounds, zoom);
            frame->viewable = project(m_geometry->viewable, bounds, zoom);
            frame->line.clear();
        }
        if (m_geometry) {
            ++m_geometryProjections;
        }
    }
    if (!m_interceptLine && (viewChanged || m_selected != selected)) {
        m_selected = selected;
        frame->selected = selected ? project(*selected, bounds, zoom) : QPolygonF();
        ++m_selectedProjections;
    }
    frame->current.reset();
    if (!m_interceptLine && selection && selection->current) {
        const auto& current = *selection->current;
        frame->current = QPointF(ViewportGeometry::scaleX(current.x, bounds, zoom),
                                 ViewportGeometry::scaleY(current.y, bounds, zoom));
    }
    frame->axePreview = axe ? std::optional<AxeOverlayPresentation::Line>(AxeOverlayPresentation::project(*axe, bounds, zoom))
                            : std::nullopt;
    m_axePreview = axe;
    m_bounds = bounds;
    m_zoom = zoom;
    m_haveProjection = true;
    m_frameVisible = m_product->visible;
    m_framePointSizeScale = m_product->pointSizeScale;
    m_frameInterceptScale = m_product->interceptScale;
    m_current = currentPoint;
    m_frame = std::move(frame);
    update();
    Q_EMIT frameChanged();
}

void PointOverlayItem::paint(QPainter* painter) {
    if (!m_frame || !m_product) {
        return;
    }
    const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.;
    const float rasterScale = Presentation::densityScale(static_cast<float>(dpr)) / static_cast<float>(dpr);
    painter->setRenderHint(QPainter::Antialiasing, true);
    if (m_interceptLine) {
        if (m_product->visible) {
            const Presentation::Style style;
            painter->setPen(QPen(nativeColour(style.line), style.lineWidth * rasterScale));
            painter->drawPolyline(m_frame->line);
        }
        return;
    }
    if (m_product->visible) {
        paintPoints(*painter, rasterScale);
    }
    if (m_frame->axePreview) {
        const auto& line = *m_frame->axePreview;
        painter->setPen(QPen(nativeColour(line.colour), Presentation::Style().lineWidth * rasterScale));
        painter->drawLine(QPointF(line.start.x, line.start.y), QPointF(line.end.x, line.end.y));
    }
}

void PointOverlayItem::paintPoints(QPainter& painter, float rasterScale) {
    painter.setPen(Qt::NoPen);
    const auto sizes = Presentation::sizes(m_product->pointSizeScale, m_product->interceptScale);
    for (const auto& pass : Presentation::passes(sizes)) {
        painter.setBrush(nativeColour(pass.colour));
        const float diameter = pass.diameter * rasterScale;
        switch (pass.group) {
            case Presentation::Group::Current:
                if (m_frame->current) {
                    const qreal radius = diameter * 0.5;
                    painter.drawEllipse(*m_frame->current, radius, radius);
                }
                break;
            case Presentation::Group::Intercepts:
                drawPoints(painter, m_frame->intercepts, diameter);
                break;
            case Presentation::Group::Viewable:
                drawPoints(painter, m_frame->viewable, diameter);
                break;
            case Presentation::Group::Selected:
                drawPoints(painter, m_frame->selected, diameter);
                break;
        }
    }
}

}
