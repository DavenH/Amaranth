#include <algorithm>
#include <utility>

#include <QLinearGradient>
#include <QPainter>
#include <QQuickWindow>

#include "DepthLineItem.h"

namespace CycleQt {
namespace {

namespace Presentation = DepthLinePresentation;

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

QColor nativeColour(const Color& colour) {
    return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
}

bool sameStroke(const Presentation::Stroke& first, const Presentation::Stroke& second) {
    return first.primitive == second.primitive && first.positions.x == second.positions.x
            && first.positions.y == second.positions.y && first.firstColour == second.firstColour
            && first.lastColour == second.lastColour;
}

bool sameEndpoint(const Presentation::Endpoint& first, const Presentation::Endpoint& second) {
    return first.position == second.position && first.colour == second.colour;
}

bool samePaint(const Presentation::Frame& first, const Presentation::Frame& second) {
    return first.lineWidth == second.lineWidth && first.pointDiameter == second.pointDiameter
            && first.strokes.size() == second.strokes.size() && first.points.size() == second.points.size()
            && std::equal(first.strokes.begin(), first.strokes.end(), second.strokes.begin(), sameStroke)
            && std::equal(first.points.begin(), first.points.end(), second.points.begin(), sameEndpoint);
}

}

DepthLineItem::DepthLineItem(QQuickItem* parent) :
        ObservedPaintedItem (parent, "DepthLineItem") {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void DepthLineItem::setSource(DepthLineSource* source) {
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    const auto serial = ++m_sourceSerial;
    m_source = source;
    if (m_source) {
        connect(m_source, &DepthLineSource::changed, this, &DepthLineItem::synchronizeSource);
        connect(m_source, &QObject::destroyed, this, [this] {
            ++m_sourceSerial;
            m_source = nullptr;
            QPointer<DepthLineItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    QPointer<DepthLineItem> alive(this);
    synchronizeSource();
    if (alive && serial == m_sourceSerial) {
        Q_EMIT sourceChanged();
    }
}

void DepthLineItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    m_haveProjection = false;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::presentationChanged, this, &DepthLineItem::projectFrame);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            QPointer<DepthLineItem> alive(this);
            projectFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    QPointer<DepthLineItem> alive(this);
    projectFrame();
    if (alive && m_viewport == viewport) {
        Q_EMIT viewportChanged();
    }
}

void DepthLineItem::synchronizeSource() {
    const auto serial = m_sourceSerial;
    const auto read = ++m_sourceReadSerial;
    QPointer<DepthLineItem> alive(this);
    QPointer<DepthLineSource> source(m_source);
    std::shared_ptr<const Presentation::Prepared> prepared;
    DepthLineSource::State state;
    if (source) {
        ++m_sourceReads;
        prepared = source->preparedDepthLines();
        if (!alive || serial != m_sourceSerial || read != m_sourceReadSerial || source != m_source) {
            return;
        }
        state = source->presentationState();
    }
    if (!alive || serial != m_sourceSerial || read != m_sourceReadSerial || source != m_source) {
        return;
    }
    m_prepared = std::move(prepared);
    m_state = state;
    projectFrame();
}

void DepthLineItem::clearFrame() {
    const bool changed = bool(m_frame);
    m_haveProjection = false;
    m_projected.reset();
    m_frame.reset();
    m_strokes.clear();
    m_endpoints.clear();
    if (changed) {
        update();
    }
    Q_EMIT frameChanged();
}

void DepthLineItem::projectFrame() {
    const auto view = m_viewport ? m_viewport->snapshot() : nullptr;
    if (!view || !m_prepared || view->bounds.width <= 0 || view->bounds.height <= 0) {
        clearFrame();
        return;
    }
    const auto diameter = PointOverlayPresentation::sizes(m_state.pointSizeScale, m_state.interceptScale).white;
    const bool viewChanged = !m_haveProjection || !sameBounds(m_bounds, view->bounds) || !(m_zoom == view->zoom);
    if (!viewChanged && m_projected == m_prepared && m_frame->pointDiameter == diameter) {
        if (m_frameVisible != m_state.visible) {
            m_frameVisible = m_state.visible;
            update();
        }
        Q_EMIT frameChanged();
        return;
    }
    auto frame = std::make_shared<Presentation::Frame>(Presentation::project(*m_prepared, view->bounds, view->zoom, diameter));
    const bool repaint = !m_frame || m_frameVisible != m_state.visible || !samePaint(*m_frame, *frame);
    m_frame = std::move(frame);
    m_projected = m_prepared;
    m_bounds = view->bounds;
    m_zoom = view->zoom;
    m_haveProjection = true;
    m_frameVisible = m_state.visible;
    ++m_projections;
    if (repaint) {
        preparePaint();
        update();
    }
    Q_EMIT frameChanged();
}

void DepthLineItem::preparePaint() {
    m_strokes.clear();
    m_strokes.reserve(m_frame->strokes.size());
    for (const auto& stroke : m_frame->strokes) {
        Stroke native { stroke.primitive, {}, QBrush(nativeColour(stroke.firstColour)) };
        native.points.reserve(stroke.positions.size());
        for (int index = 0; index < stroke.positions.size(); ++index) {
            native.points.append(QPointF(stroke.positions.x[index], stroke.positions.y[index]));
        }
        if (stroke.primitive == Presentation::Primitive::Gradient && native.points.size() >= 2) {
            QLinearGradient gradient(native.points.front(), native.points.back());
            gradient.setInterpolationMode(QGradient::ComponentInterpolation);
            gradient.setColorAt(0, nativeColour(stroke.firstColour));
            gradient.setColorAt(1, nativeColour(stroke.lastColour));
            native.brush = QBrush(gradient);
        }
        m_strokes.push_back(std::move(native));
    }
    m_endpoints.clear();
    m_endpoints.reserve(m_frame->points.size());
    for (const auto& point : m_frame->points) {
        m_endpoints.push_back({ QPointF(point.position.x, point.position.y), nativeColour(point.colour) });
    }
}

void DepthLineItem::paint(QPainter* painter) {
    if (!m_frame || !m_frameVisible) {
        return;
    }
    const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.;
    const float rasterScale = PointOverlayPresentation::densityScale(float(dpr)) / float(dpr);
    painter->setRenderHint(QPainter::Antialiasing, true);
    for (const auto& stroke : m_strokes) {
        painter->setPen(QPen(stroke.brush, m_frame->lineWidth * rasterScale));
        if (stroke.primitive == Presentation::Primitive::Strip) {
            painter->drawPolyline(stroke.points);
        } else if (stroke.points.size() >= 2) {
            painter->drawLine(stroke.points.front(), stroke.points.back());
        }
    }
    painter->setPen(Qt::NoPen);
    const qreal radius = m_frame->pointDiameter * rasterScale * 0.5;
    for (const auto& endpoint : m_endpoints) {
        painter->setBrush(endpoint.colour);
        painter->drawEllipse(endpoint.point, radius, radius);
    }
}

}
