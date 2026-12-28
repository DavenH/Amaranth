#include <utility>

#include <QBrush>
#include <QLinearGradient>
#include <QPainter>
#include <QPolygonF>

#include "IrModellerGraphicItem.h"

namespace CycleQt {
namespace {
    namespace Graphic = IrModellerGraphicPresentation;

    QColor nativeColour(const Color& colour) {
        return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
    }

    bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
        return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
                && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
    }

    QBrush nativeGradient(const Graphic::Frame& frame) {
        const qreal firstY = frame.gradientY.front();
        const qreal lastY = frame.gradientY.back();
        QLinearGradient gradient(0, firstY, 0, lastY);
        // CommonGL interpolates straight RGBA; QGradient defaults to premultiplied colors.
        gradient.setInterpolationMode(QGradient::ComponentInterpolation);
        QGradientStops stops;
        stops.reserve(qsizetype(frame.gradientY.size()));
        for (size_t index = 0; index < frame.gradientY.size(); ++index) {
            stops.append({ (frame.gradientY[index] - firstY) / (lastY - firstY), nativeColour(frame.gradientColors[index]) });
        }
        gradient.setStops(stops);
        return QBrush(gradient);
    }
}

struct IrModellerGraphicItem::ProjectedFrame {
    ProjectedFrame(Graphic::Frame next, const ViewportGeometry::Bounds& bounds) :
            graphic (std::move(next))
        ,   clip    (0, 0, bounds.width, bounds.height) {
        if (graphic.gradientY.size() >= 2) {
            gradient = nativeGradient(graphic);
            gradientRect = QRectF(QPointF(graphic.firstX, graphic.gradientY.front()),
                    QPointF(graphic.lastX, graphic.gradientY.back())).normalized();
        }
        impulse.reserve(qsizetype(graphic.impulseX.size()));
        for (size_t index = 0; index < graphic.impulseX.size(); ++index) {
            impulse.append(QPointF(graphic.impulseX[index], graphic.impulseY[index]));
        }
    }

    Graphic::Frame graphic;
    QRectF clip;
    QRectF gradientRect;
    QBrush gradient;
    QPolygonF impulse;
};

IrModellerGraphicItem::IrModellerGraphicItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(false);
    setActiveFocusOnTab(false);
    setClip(true);
}

IrModellerGraphicItem::~IrModellerGraphicItem() = default;

std::shared_ptr<const Graphic::Frame> IrModellerGraphicItem::frame() const {
    return m_frame != nullptr ? std::shared_ptr<const Graphic::Frame>(m_frame, &m_frame->graphic) : nullptr;
}

void IrModellerGraphicItem::setSource(IrModellerCurveModel* source) {
    if (m_source == source) {
        return;
    }
    if (m_source != nullptr) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (m_source != nullptr) {
        connect(m_source, &IrModellerCurveModel::graphicChanged, this, &IrModellerGraphicItem::synchronizeFrame);
        connect(m_source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            const QPointer<IrModellerGraphicItem> alive(this);
            synchronizeFrame();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<IrModellerGraphicItem> alive(this);
    synchronizeFrame();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void IrModellerGraphicItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport != nullptr) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (m_viewport != nullptr) {
        connect(m_viewport, &WaveformViewportModel::viewportChanged, this, &IrModellerGraphicItem::synchronizeFrame);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<IrModellerGraphicItem> alive(this);
            synchronizeFrame();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<IrModellerGraphicItem> alive(this);
    synchronizeFrame();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void IrModellerGraphicItem::synchronizeFrame() {
    const auto prepared = m_source != nullptr ? m_source->preparedGraphic() : nullptr;
    const auto viewport = m_viewport != nullptr ? m_viewport->snapshot() : nullptr;
    const auto bounds = viewport != nullptr ? viewport->bounds : ViewportGeometry::Bounds { 0, 0 };
    const auto zoom = viewport != nullptr ? viewport->zoom : ZoomRect {};
    if (m_prepared == prepared && sameBounds(m_bounds, bounds) && m_zoom == zoom) {
        return;
    }
    m_prepared = prepared;
    m_bounds = bounds;
    m_zoom = zoom;
    std::shared_ptr<const ProjectedFrame> next;
    if (prepared != nullptr && bounds.width > 0 && bounds.height > 0) {
        next = std::make_shared<const ProjectedFrame>(Graphic::project(*prepared, bounds, zoom), bounds);
        ++m_frameBuilds;
    }
    if (m_frame == next) {
        return;
    }
    m_frame = std::move(next);
    ++m_frameUpdates;
    update();
    Q_EMIT frameChanged();
}

void IrModellerGraphicItem::paint(QPainter* painter) {
    // Qt blocks GUI updates during paint; retain one immutable, fully owning frame.
    const auto frame = m_frame;
    if (frame == nullptr) {
        return;
    }
    const auto& graphic = frame->graphic;
    painter->save();
    painter->setClipRect(frame->clip, Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing, false);
    for (const auto& mask : graphic.underlayMasks) {
        painter->fillRect(QRectF(QPointF(mask.x1, mask.y1), QPointF(mask.x2, mask.y2)).normalized(), nativeColour(mask.colour));
    }
    for (const auto& line : graphic.underlayLines) {
        painter->setPen(QPen(nativeColour(line.colour), 1, Qt::SolidLine, Qt::FlatCap));
        painter->drawLine(QLineF(line.x1, line.y1, line.x2, line.y2));
    }
    painter->setRenderHint(QPainter::Antialiasing);
    painter->fillRect(frame->gradientRect, frame->gradient);
    painter->setPen(QPen(nativeColour(graphic.strokeColor), graphic.strokeWidth, Qt::SolidLine, Qt::FlatCap));
    painter->drawPolyline(frame->impulse);
    painter->restore();
}

}
