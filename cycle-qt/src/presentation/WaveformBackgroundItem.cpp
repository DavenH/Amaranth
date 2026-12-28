#include <QPainter>

#include "WaveformBackgroundItem.h"

namespace CycleQt {
namespace {
    QColor nativeColour(const Color& colour) {
        return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
    }

    void fill(QPainter& painter, const ViewportPresentation::Fill& rect) {
        const QRectF bounds(QPointF(rect.x1, rect.y1), QPointF(rect.x2, rect.y2));
        painter.fillRect(bounds.normalized(), nativeColour(rect.colour));
    }
}

WaveformBackgroundItem::WaveformBackgroundItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
}

void WaveformBackgroundItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport != nullptr) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (m_viewport != nullptr) {
        connect(m_viewport, &WaveformViewportModel::presentationChanged, this,
                &WaveformBackgroundItem::synchronizeBackground);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<WaveformBackgroundItem> alive(this);
            synchronizeBackground();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<WaveformBackgroundItem> alive(this);
    synchronizeBackground();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void WaveformBackgroundItem::setForeground(bool foreground) {
    if (m_foreground == foreground) {
        return;
    }
    m_foreground = foreground;
    setOpaquePainting(!foreground);
    update();
    const QPointer<WaveformBackgroundItem> alive(this);
    synchronizeBackground();
    if (alive) {
        Q_EMIT foregroundChanged();
    }
}

void WaveformBackgroundItem::synchronizeBackground() {
    const auto snapshot = m_viewport != nullptr ? m_viewport->snapshot() : nullptr;
    const auto next = snapshot != nullptr ? (m_foreground ? snapshot->foreground : snapshot->background) : nullptr;
    if (m_background == next) {
        return;
    }
    m_background = next;
    ++m_backgroundUpdates;
    update();
    Q_EMIT backgroundChanged();
}

void WaveformBackgroundItem::paint(QPainter* painter) {
    // Painting only borrows the immutable numeric background, never the source or viewport model.
    const auto background = m_background;
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing, false);
    if (!m_foreground) {
        painter->fillRect(boundingRect(), Qt::black);
    }
    if (background != nullptr) {
        for (const auto& rect : background->fills) {
            fill(*painter, rect);
        }
        for (const auto& line : background->lines) {
            painter->setPen(QPen(nativeColour(line.colour), 1));
            painter->drawLine(QLineF(line.x1, line.y1, line.x2, line.y2));
        }
        for (const auto& rect : background->overlays) {
            fill(*painter, rect);
        }
    }
    painter->restore();
}

}
