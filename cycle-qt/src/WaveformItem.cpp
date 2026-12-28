#include <QCursor>
#include <QHoverEvent>
#include <QWheelEvent>

#include "WaveformItem.h"
#include "ViewportWheelInput.h"
#include "presentation/CurveLayerItem.h"

namespace CycleQt {

WaveformItem::WaveformItem(QQuickItem* parent) : QQuickItem(parent) {
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(true);
    setCursor(QCursor(Qt::CrossCursor));
}

qulonglong WaveformItem::revision() const {
    return m_snapshot != nullptr ? m_snapshot->revision : 0;
}

int WaveformItem::pointCount() const {
    return m_snapshot != nullptr ? m_snapshot->pointCount : 0;
}

void WaveformItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport != nullptr) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (m_viewport != nullptr) {
        connect(m_viewport, &WaveformViewportModel::presentationChanged, this, &WaveformItem::synchronizeCurve);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<WaveformItem> alive(this);
            synchronizeCurve();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<WaveformItem> alive(this);
    synchronizeCurve();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void WaveformItem::synchronizeCurve() {
    const auto next = m_viewport != nullptr ? m_viewport->snapshot() : nullptr;
    if (m_snapshot == next) {
        return;
    }
    const bool curvesChanged = m_snapshot == nullptr || next == nullptr || m_snapshot->curves != next->curves;
    m_snapshot = next;
    if (curvesChanged) {
        synchronizeLayers();
    }
    Q_EMIT snapshotChanged();
}

void WaveformItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_size = next.size();
        for (auto* layer : m_layers) {
            layer->setSize(m_size);
        }
    }
}

void WaveformItem::wheelEvent(QWheelEvent* event) {
    applyViewportWheel(m_viewport, *event);
}

void WaveformItem::setHovered(bool hovered) {
    setAcceptHoverEvents(false);
    updateHovered(hovered);
}

void WaveformItem::setOutlineWidth(float width) {
    if (!qIsFinite(width) || width <= 0.f || m_outlineWidth == width) {
        return;
    }
    m_outlineWidth = width;
    for (auto* layer : m_layers) {
        layer->setOutlineWidth(width);
    }
    Q_EMIT outlineWidthChanged();
}

void WaveformItem::updateHovered(bool hovered) {
    if (m_hovered != hovered) {
        m_hovered = hovered;
        Q_EMIT hoveredChanged();
    }
}

void WaveformItem::hoverEnterEvent(QHoverEvent* event) {
    event->accept();
    updateHovered(true);
}

void WaveformItem::hoverLeaveEvent(QHoverEvent* event) {
    event->accept();
    updateHovered(false);
}

void WaveformItem::synchronizeLayers() {
    const auto count = m_snapshot ? m_snapshot->curves.size() : 0;
    while (m_layers.size() > count) {
        delete m_layers.back();
        m_layers.pop_back();
    }
    while (m_layers.size() < count) {
        auto* layer = new CurveLayerItem(this, CurveLayerItem::Outline::Antialiased, m_geometryUploads);
        layer->setSize(m_size);
        layer->setOutlineWidth(m_outlineWidth);
        m_layers.push_back(layer);
    }
    for (std::size_t index = 0; index < count; ++index) {
        m_layers[index]->publish(m_snapshot->curves[index]);
    }
}

}
