#include <utility>

#include <QPainter>
#include <QQuickWindow>

#include <UI/Presentation/PointOverlayPresentation.h>

#include "SurfaceOverlayItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(const Color& value) {
    return QColor::fromRgbF(value.v[0], value.v[1], value.v[2], value.alpha());
}

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

}

SurfaceOverlayItem::SurfaceOverlayItem(QQuickItem* parent) :
        ObservedPaintedItem (parent, "SurfaceOverlayItem") {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void SurfaceOverlayItem::setSource(SurfaceOverlaySource* source) {
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    const auto serial = ++m_sourceSerial;
    m_source = source;
    if (source) {
        connect(source, &PointOverlaySource::changed, this, &SurfaceOverlayItem::synchronizeSource);
        connect(source, &QObject::destroyed, this, [this] {
            ++m_sourceSerial;
            m_source = nullptr;
            QPointer<SurfaceOverlayItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    QPointer<SurfaceOverlayItem> alive(this);
    synchronizeSource();
    if (alive && serial == m_sourceSerial) {
        Q_EMIT sourceChanged();
    }
}

void SurfaceOverlayItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    m_haveProjection = false;
    if (viewport) {
        connect(viewport, &WaveformViewportModel::presentationChanged, this, &SurfaceOverlayItem::projectFrame);
        connect(viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            QPointer<SurfaceOverlayItem> alive(this);
            projectFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    QPointer<SurfaceOverlayItem> alive(this);
    projectFrame();
    if (alive && m_viewport == viewport) {
        Q_EMIT viewportChanged();
    }
}

void SurfaceOverlayItem::setTagsOnly(bool tagsOnly) {
    if (m_tagsOnly == tagsOnly) {
        return;
    }
    m_tagsOnly = tagsOnly;
    m_haveProjection = false;
    QPointer<SurfaceOverlayItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT tagsOnlyChanged();
    }
}

void SurfaceOverlayItem::synchronizeSource() {
    const auto serial = m_sourceSerial;
    const auto read = ++m_readSerial;
    const QPointer<SurfaceOverlaySource> source(m_source);
    QPointer<SurfaceOverlayItem> alive(this);
    const auto product = source ? source->surfaceSnapshot() : nullptr;
    if (!alive || serial != m_sourceSerial || read != m_readSerial || source != m_source) {
        return;
    }
    m_product = product;
    projectFrame();
}

void SurfaceOverlayItem::projectFrame() {
    const auto view = m_viewport ? m_viewport->snapshot() : nullptr;
    if (!view || !m_product || !m_product->paths) {
        m_frame.reset();
        m_projected.reset();
        m_strokes.clear();
        m_tagPaint.clear();
        m_haveProjection = false;
        update();
        Q_EMIT frameChanged();
        return;
    }
    const bool visible = m_tagsOnly ? m_product->tagsVisible : m_product->visible;
    const bool projection = !m_haveProjection || m_projected != m_product->paths
            || !sameBounds(m_bounds, view->bounds) || !(m_zoom == view->zoom)
            || (m_tagsOnly ? m_pointScale != m_product->pointSizeScale : m_oppositeCube != m_product->oppositeCube);
    if (!projection) {
        if (std::exchange(m_visible, visible) != visible) {
            update();
        }
        Q_EMIT frameChanged();
        return;
    }
    if (m_tagsOnly) {
        m_pointScale = m_product->pointSizeScale;
        m_frame = std::make_shared<const SurfaceOverlayPresentation::Frame>(SurfaceOverlayPresentation::projectTags(
                *m_product->paths, view->bounds, view->zoom, m_tagPaint.metrics(m_pointScale)));
    } else {
        const auto parents = m_product->pairCubes;
        const int current = m_product->oppositeCube;
        const auto highlighted = [parents, current](std::size_t index) {
            return current >= 0 && parents && index < parents->size() && (*parents)[index] == current;
        };
        m_frame = std::make_shared<const SurfaceOverlayPresentation::Frame>(SurfaceOverlayPresentation::projectLines(
                *m_product->paths, view->bounds, view->zoom, highlighted));
    }
    m_projected = m_product->paths;
    m_bounds = view->bounds;
    m_zoom = view->zoom;
    m_oppositeCube = m_product->oppositeCube;
    m_visible = visible;
    m_haveProjection = true;
    ++m_projections;
    preparePaint();
    update();
    Q_EMIT frameChanged();
}

void SurfaceOverlayItem::preparePaint() {
    m_strokes.clear();
    float width = 1.f;
    bool smooth = true;
    for (const auto& stroke : m_frame->strokes) {
        if (stroke.widthBefore) {
            width = *stroke.widthBefore;
        }
        if (stroke.smoothingBefore != SurfaceOverlayPresentation::Smoothing::Keep) {
            smooth = stroke.smoothingBefore == SurfaceOverlayPresentation::Smoothing::Enable;
        }
        Stroke native { {}, nativeColour(stroke.colour), width, smooth,
                        stroke.primitive == SurfaceOverlayPresentation::Primitive::Strip };
        native.positions.reserve(stroke.positions.size());
        for (int index = 0; index < stroke.positions.size(); ++index) {
            native.positions.append(QPointF(stroke.positions.x[index], stroke.positions.y[index]));
        }
        m_strokes.push_back(std::move(native));
        if (stroke.widthAfter) {
            width = *stroke.widthAfter;
        }
    }
    m_tagPaint.prepare(m_frame->tags);
}

void SurfaceOverlayItem::paint(QPainter* painter) {
    if (!m_frame || !m_visible) {
        return;
    }
    const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.;
    const float scale = PointOverlayPresentation::densityScale(float(dpr)) / float(dpr);
    for (const auto& stroke : m_strokes) {
        painter->setRenderHint(QPainter::Antialiasing, stroke.smooth);
        painter->setPen(QPen(stroke.colour, stroke.width * scale));
        if (stroke.strip) {
            painter->drawPolyline(stroke.positions);
        } else if (stroke.positions.size() == 2) {
            painter->drawLine(stroke.positions.front(), stroke.positions.back());
        }
    }
    m_tagPaint.paint(painter);
}

}
