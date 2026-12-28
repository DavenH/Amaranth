#include <QPainter>
#include <QQuickWindow>
#include <QtMath>

#include "SelectionOverlayItem.h"

namespace CycleQt {
namespace {

namespace Presentation = SelectionOverlayPresentation;

const QImage& originalGrip() {
    static const QImage image(QStringLiteral(":/cycle-native/resources/cycle-v1/grabtex.png"));
    return image;
}

QColor nativeColour(const Color& colour) {
    return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
}

QImage modulatedGrip(const Color& colour) {
    // TextureGL uploads JUCE's premultiplied bytes with SRC_ALPHA blending.
    // Retain that literal alpha treatment while Qt owns texture submission.
    auto bytes = originalGrip().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    bytes.reinterpretAsFormat(QImage::Format_ARGB32);
    auto tinted = bytes.convertToFormat(QImage::Format_RGB32).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&tinted);
    painter.setCompositionMode(QPainter::CompositionMode_Multiply);
    painter.fillRect(tinted.rect(), nativeColour(colour));
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    painter.drawImage(QPoint(0, 0), originalGrip());
    return tinted;
}

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

qreal aliasedLineWidth(float width, float density, float dpr) {
    // GL_LINE_SMOOTH is disabled: OpenGL rounds physical widths and clamps at 1.
    return qMax(1, qRound(width * density)) / qreal(dpr);
}

QRectF gripTarget(const juce::Rectangle<float>& bounds, float dpr) {
    // GL quad fragments have half-integer centres. Keep its left/top coverage
    // at an exact half-pixel edge instead of Qt's upward image-position tie.
    const QPointF origin(qCeil(bounds.getX() * dpr - 0.5f) / qreal(dpr),
                         qCeil(bounds.getY() * dpr - 0.5f) / qreal(dpr));
    return { origin, QSizeF(bounds.getWidth(), bounds.getHeight()) };
}

void paintBox(QPainter& painter, const Presentation::Box& box, float density, float dpr) {
    const auto& fill = box.fill;
    const QRectF bounds(QPointF(fill.x1, fill.y1), QPointF(fill.x2, fill.y2));
    painter.fillRect(bounds.normalized(), nativeColour(fill.colour));
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(nativeColour(box.outline), aliasedLineWidth(box.lineWidth, density, dpr)));
    painter.drawRect(bounds.normalized());
}

}

SelectionOverlayItem::SelectionOverlayItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
}

void SelectionOverlayItem::setSource(PointOverlaySource* source) {
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    ++m_sourceSerial;
    m_source = source;
    if (m_source) {
        connect(m_source, &PointOverlaySource::changed, this, &SelectionOverlayItem::synchronizeSource);
        connect(m_source, &QObject::destroyed, this, [this] {
            ++m_sourceSerial;
            m_source = nullptr;
            QPointer<SelectionOverlayItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    QPointer<SelectionOverlayItem> alive(this);
    synchronizeSource();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void SelectionOverlayItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    m_haveProjection = false;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::presentationChanged, this, &SelectionOverlayItem::projectFrame);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            QPointer<SelectionOverlayItem> alive(this);
            projectFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    QPointer<SelectionOverlayItem> alive(this);
    projectFrame();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void SelectionOverlayItem::synchronizeSource() {
    const auto serial = m_sourceSerial;
    QPointer<SelectionOverlayItem> alive(this);
    const auto source = m_source;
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

void SelectionOverlayItem::projectFrame() {
    const auto viewport = m_viewport ? m_viewport->snapshot() : nullptr;
    const auto selection = m_product ? m_product->selectionOverlay : nullptr;
    const auto pencil = m_product ? m_product->pencilPath : nullptr;
    if (!viewport || (!selection && !pencil) || viewport->bounds.width <= 0 || viewport->bounds.height <= 0) {
        m_haveProjection = false;
        prepareSelection(nullptr, true);
        preparePencil(nullptr, true);
        update();
        Q_EMIT frameChanged();
        return;
    }
    const bool viewChanged = !m_haveProjection || !sameBounds(m_bounds, viewport->bounds) || !(m_zoom == viewport->zoom);
    const bool sameSelection = (!selection && !m_state) || (selection && m_state && *m_state == *selection);
    const bool samePencil = (!pencil && !m_pencilState) || (pencil && m_pencilState && *m_pencilState == *pencil);
    if (!viewChanged && sameSelection && samePencil) {
        Q_EMIT frameChanged();
        return;
    }
    m_bounds = viewport->bounds;
    m_zoom = viewport->zoom;
    prepareSelection(selection, viewChanged);
    preparePencil(pencil, viewChanged);
    m_haveProjection = true;
    update();
    Q_EMIT frameChanged();
}

void SelectionOverlayItem::prepareSelection(std::shared_ptr<const Presentation::State> state, bool viewChanged) {
    if (!state) {
        m_state.reset();
        m_corners.reset();
        m_frame.reset();
        return;
    }
    if (!viewChanged && m_state && *m_state == *state) {
        return;
    }
    if (viewChanged || !m_state || !m_state->sameGeometry(*state)) {
        m_corners = Presentation::projectCorners(*state, m_bounds, m_zoom);
        ++m_projections;
    }
    m_state = std::move(state);
    m_frame = std::make_shared<Presentation::Frame>(Presentation::frame(
            *m_state, m_corners, { float(originalGrip().width()), float(originalGrip().height()) }));
    if (m_frame->finalSelection && (!m_haveGripTint || !(m_gripColour == m_frame->finalSelection->grip.colour))) {
        m_gripColour = m_frame->finalSelection->grip.colour;
        m_grip = modulatedGrip(m_gripColour);
        m_haveGripTint = true;
    }
}

void SelectionOverlayItem::preparePencil(std::shared_ptr<const PencilPathPresentation::State> state, bool viewChanged) {
    if (!state || !state->path || state->path->empty()) {
        m_pencilState = std::move(state);
        m_path.reset();
        m_pencilFrame.reset();
        m_pencilPolygon.clear();
        return;
    }
    if (viewChanged || !m_pencilState || m_pencilState->path != state->path) {
        m_path = PencilPathPresentation::projectPath(*state->path, m_bounds, m_zoom);
        m_pencilPolygon.clear();
        m_pencilPolygon.reserve(m_path->size());
        for (int index = 0; index < m_path->size(); ++index) {
            m_pencilPolygon.append(QPointF(m_path->x[index], m_path->y[index]));
        }
        ++m_pathProjections;
    }
    m_pencilState = std::move(state);
    const auto finalSelection = m_frame ? m_frame->finalSelection : std::optional<Presentation::FinalSelection>();
    m_pencilFrame = std::make_shared<PencilPathPresentation::Frame>(PencilPathPresentation::frame(
            *m_pencilState, m_path, m_bounds, m_zoom, PencilPathPresentation::inheritedLineWidth(finalSelection)));
}

void SelectionOverlayItem::paint(QPainter* painter) {
    if (!m_frame && !m_pencilFrame) {
        return;
    }
    const float dpr = window() ? float(window()->effectiveDevicePixelRatio()) : 1.f;
    const float density = PointOverlayPresentation::densityScale(dpr);
    if (m_frame && m_frame->finalSelection) {
        const auto& selection = *m_frame->finalSelection;
        paintBox(*painter, selection.box, density, dpr);
        if (selection.highlightedEdge) {
            const auto& edge = *selection.highlightedEdge;
            painter->setPen(QPen(nativeColour(edge.colour), aliasedLineWidth(selection.highlightWidth, density, dpr)));
            painter->drawLine(QPointF(edge.x1, edge.y1), QPointF(edge.x2, edge.y2));
        }
        painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter->drawImage(gripTarget(selection.grip.bounds, dpr), m_grip);
    }
    if (m_pencilFrame) {
        const auto& path = *m_pencilFrame;
        const qreal width = path.lineWidth * density / dpr;
        painter->setRenderHint(QPainter::Antialiasing, true);
        if (path.tail) {
            const auto& tail = *path.tail;
            painter->setPen(QPen(nativeColour(tail.colour), width));
            painter->drawLine(QPointF(tail.x1, tail.y1), QPointF(tail.x2, tail.y2));
        }
        painter->setPen(QPen(nativeColour(PencilPathPresentation::Style().body), width));
        painter->drawPolyline(m_pencilPolygon);
    }
    if (m_frame && m_frame->marquee) {
        paintBox(*painter, *m_frame->marquee, density, dpr);
    }
}

}
