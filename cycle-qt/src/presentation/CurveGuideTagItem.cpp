#include "CurveGuideTagItem.h"

namespace CycleQt {
namespace {

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

}

CurveGuideTagItem::CurveGuideTagItem(QQuickItem* parent) :
        ObservedPaintedItem (parent, "CurveGuideTagItem") {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void CurveGuideTagItem::setSource(NumericCurveSource* source) {
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    const auto serial = ++m_sourceSerial;
    m_source = source;
    if (source) {
        connect(source, &NumericCurveSource::curveGuideTagsChanged, this, &CurveGuideTagItem::projectFrame);
        connect(source, &QObject::destroyed, this, [this] {
            const auto serial = ++m_sourceSerial;
            m_source = nullptr;
            const QPointer<CurveGuideTagItem> alive(this);
            projectFrame();
            if (alive && serial == m_sourceSerial) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<CurveGuideTagItem> alive(this);
    projectFrame();
    if (alive && serial == m_sourceSerial) {
        Q_EMIT sourceChanged();
    }
}

void CurveGuideTagItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    const auto serial = ++m_viewportSerial;
    m_viewport = viewport;
    m_haveProjection = false;
    if (viewport) {
        connect(viewport, &WaveformViewportModel::presentationChanged, this, &CurveGuideTagItem::projectFrame);
        connect(viewport, &WaveformViewportModel::sourceChanged, this, &CurveGuideTagItem::projectFrame);
        connect(viewport, &QObject::destroyed, this, [this] {
            const auto serial = ++m_viewportSerial;
            m_viewport = nullptr;
            const QPointer<CurveGuideTagItem> alive(this);
            projectFrame();
            if (alive && serial == m_viewportSerial) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<CurveGuideTagItem> alive(this);
    projectFrame();
    if (alive && serial == m_viewportSerial) {
        Q_EMIT viewportChanged();
    }
}

void CurveGuideTagItem::clearFrame() {
    const bool changed = bool(m_frame);
    m_frame.reset();
    m_projected.reset();
    m_tagPaint.clear();
    m_haveProjection = false;
    if (changed) {
        update();
    }
    Q_EMIT frameChanged();
}

void CurveGuideTagItem::projectFrame() {
    const auto view = m_viewport ? m_viewport->snapshot() : nullptr;
    const auto publication = m_source ? m_source->curveGuideTags() : CurveGuideTagPublication {};
    if (!view || !m_source || m_viewport->source() != m_source || !publication.prepared
            || view->bounds.width <= 0 || view->bounds.height <= 0) {
        clearFrame();
        return;
    }
    if (m_haveProjection && m_projected == publication.prepared
            && m_pointScale == publication.rawPointSize && sameBounds(m_bounds, view->bounds) && m_zoom == view->zoom) {
        return;
    }
    const bool hadTags = m_frame && !m_frame->tags.empty();
    m_pointScale = publication.rawPointSize;
    m_frame = std::make_shared<const CurveGuideTagPresentation::Frame>(CurveGuideTagPresentation::project(
            *publication.prepared, view->bounds, view->zoom, m_tagPaint.metrics(m_pointScale)));
    m_projected = publication.prepared;
    m_bounds = view->bounds;
    m_zoom = view->zoom;
    m_haveProjection = true;
    ++m_projections;
    m_tagPaint.prepare(m_frame->tags);
    if (hadTags || !m_frame->tags.empty()) {
        update();
    }
    Q_EMIT frameChanged();
}

void CurveGuideTagItem::paint(QPainter* painter) {
    if (m_frame) {
        m_tagPaint.paint(painter);
    }
}

}
