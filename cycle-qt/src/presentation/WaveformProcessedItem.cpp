#include <utility>

#include <QThread>

#include "WaveformProcessedItem.h"
#include "CurveLayerItem.h"
#include "SmoothLineItem.h"

namespace CycleQt {
namespace {

namespace Presentation = WaveformProcessedPresentation;
namespace Waterfall = WaveformWaterfallPresentation;

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

SmoothLineItem::Stroke nativeStroke(const std::vector<juce::Point<float>>& points, const Color& colour) {
    SmoothLineItem::Stroke result;
    result.brush = QBrush(QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha()));
    result.points.reserve(qsizetype(points.size()));
    for (const auto& point : points) {
        result.points.append(QPointF(point.x, point.y));
    }
    return result;
}

void publishHistory(SmoothLineItem& item, const std::shared_ptr<const Waterfall::Frame>& frame) {
    std::vector<SmoothLineItem::Stroke> lines;
    if (frame) {
        lines.reserve(frame->traces.size());
        for (const auto& trace : frame->traces) {
            lines.push_back(nativeStroke(trace.points, trace.colour));
        }
    }
    item.publish(std::move(lines), frame ? frame->lineWidth : 1.f, !frame || frame->smoothing);
}

void publishOutline(SmoothLineItem& item, const std::shared_ptr<const Presentation::Frame>& frame) {
    std::vector<SmoothLineItem::Stroke> lines;
    if (frame) {
        lines.push_back(nativeStroke(frame->outline, frame->outlineColour));
    }
    item.publish(std::move(lines));
}

}

struct WaveformProcessedItem::Layers {
    explicit Layers(QQuickItem* parent) :
            history          (new SmoothLineItem(parent))
        ,   fill             (new CurveLayerItem(parent))
        ,   outline          (new SmoothLineItem(parent))
        ,   waterfallBuilder (builder) {
        history->setObjectName(QStringLiteral("waveformWaterfallHistory"));
        fill->setObjectName(QStringLiteral("processedWaveformFill"));
        outline->setObjectName(QStringLiteral("processedWaveformOutline"));
    }

    SmoothLineItem* history;
    CurveLayerItem* fill;
    SmoothLineItem* outline;
    Presentation::Builder builder;
    Waterfall::Builder waterfallBuilder;
    std::shared_ptr<const Presentation::Prepared> projected;
    std::shared_ptr<const Waterfall::Prepared> projectedHistory;
    Presentation::State state;
    ViewportGeometry::Bounds bounds { 0, 0 };
    ZoomRect zoom;
};

WaveformProcessedItem::WaveformProcessedItem(QQuickItem* parent) :
        QQuickItem (parent)
    ,   m_layers   (std::make_unique<Layers>(this)) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
}

WaveformProcessedItem::~WaveformProcessedItem() = default;

QQuickItem* WaveformProcessedItem::outlineLayer() const {
    return m_layers->outline;
}

QQuickItem* WaveformProcessedItem::historyLayer() const {
    return m_layers->history;
}

void WaveformProcessedItem::setSource(WaveformProcessedSource* source) {
    Q_ASSERT(!source || source->thread() == thread());
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (source) {
        connect(source, &WaveformProcessedSource::waveformChanged, this, &WaveformProcessedItem::synchronizeSource);
        connect(source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            const QPointer<WaveformProcessedItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<WaveformProcessedItem> alive(this);
    synchronizeSource();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void WaveformProcessedItem::setViewport(WaveformViewportModel* viewport) {
    Q_ASSERT(!viewport || viewport->thread() == thread());
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (viewport) {
        connect(viewport, &WaveformViewportModel::viewportChanged, this, &WaveformProcessedItem::projectFrame);
        connect(viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<WaveformProcessedItem> alive(this);
            projectFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<WaveformProcessedItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void WaveformProcessedItem::setHovered(bool hovered) {
    if (m_hovered == hovered) {
        return;
    }
    m_hovered = hovered;
    const QPointer<WaveformProcessedItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT hoveredChanged();
    }
}

void WaveformProcessedItem::synchronizeSource() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto serial = ++m_sourceSerial;
    const QPointer<WaveformProcessedItem> alive(this);
    std::shared_ptr<const Presentation::Prepared> next;
    std::shared_ptr<const Waterfall::Prepared> history;
    Presentation::State state;
    if (m_source) {
        ++m_sourceReads;
        next = m_source->preparedWaveform();
        if (!alive || serial != m_sourceSerial) {
            return;
        }
        history = m_source->preparedWaterfall();
        if (!alive || serial != m_sourceSerial) {
            return;
        }
        state = m_source->presentationState();
    }
    if (!alive || serial != m_sourceSerial) {
        return;
    }
    m_prepared = std::move(next);
    m_waterfall = std::move(history);
    m_state = state;
    projectFrame();
}

void WaveformProcessedItem::projectFrame() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto snapshot = m_viewport ? m_viewport->snapshot() : nullptr;
    if ((!m_prepared && !m_waterfall) || !snapshot || snapshot->bounds.width <= 0 || snapshot->bounds.height <= 0) {
        m_layers->projected.reset();
        m_layers->projectedHistory.reset();
        publishFrame(nullptr, nullptr);
        return;
    }
    auto state = m_state;
    state.mouseOver = m_hovered;
    if (m_layers->projected == m_prepared && m_layers->projectedHistory == m_waterfall && m_layers->state == state
            && sameBounds(m_layers->bounds, snapshot->bounds) && m_layers->zoom == snapshot->zoom) {
        return;
    }
    m_layers->projected = m_prepared;
    m_layers->projectedHistory = m_waterfall;
    m_layers->state = state;
    m_layers->bounds = snapshot->bounds;
    m_layers->zoom = snapshot->zoom;
    ++m_projectionBuilds;
    auto frame = m_prepared ? std::make_shared<const Presentation::Frame>(m_layers->builder.project(
            *m_prepared, state, snapshot->bounds, snapshot->zoom)) : nullptr;
    auto waterfall = m_waterfall ? std::make_shared<const Waterfall::Frame>(m_layers->waterfallBuilder.project(
            *m_waterfall, { state.drawWave, state.mouseOver }, snapshot->bounds, snapshot->zoom)) : nullptr;
    publishFrame(std::move(frame), std::move(waterfall));
}

void WaveformProcessedItem::publishFrame(std::shared_ptr<const Presentation::Frame> frame,
                                       std::shared_ptr<const Waterfall::Frame> waterfall) {
    if (m_frame == frame && m_waterfallFrame == waterfall) {
        return;
    }
    const bool historyChanged = m_waterfallFrame != waterfall;
    m_frame = std::move(frame);
    m_waterfallFrame = std::move(waterfall);
    if (historyChanged) {
        publishHistory(*m_layers->history, m_waterfallFrame);
    }
    m_layers->fill->publish(m_frame
            ? std::shared_ptr<const CurvePresentation::Product>(m_frame, &m_frame->fill) : nullptr);
    publishOutline(*m_layers->outline, m_frame);
    Q_EMIT frameChanged();
}

void WaveformProcessedItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_layers->history->setSize(next.size());
        m_layers->fill->setSize(next.size());
        m_layers->outline->setSize(next.size());
    }
}

}
