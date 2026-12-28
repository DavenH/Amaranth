#include <QSGFlatColorMaterial>
#include <QSGGeometryNode>

#include "EnvelopePlaybackItem.h"

namespace CycleQt {

EnvelopePlaybackItem::EnvelopePlaybackItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
}

void EnvelopePlaybackItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::viewportChanged, this, &EnvelopePlaybackItem::projectFrame);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            projectFrame();
            Q_EMIT viewportChanged();
        });
    }
    projectFrame();
    Q_EMIT viewportChanged();
}

void EnvelopePlaybackItem::setPlaybackPosition(float position) {
    if (!qIsFinite(position) || m_position == position) {
        return;
    }
    m_position = position;
    projectFrame();
    Q_EMIT positionChanged();
}

void EnvelopePlaybackItem::projectFrame() {
    m_frame.reset();
    const auto view = m_viewport ? m_viewport->snapshot() : nullptr;
    if (view && view->bounds.width > 0 && view->bounds.height > 0 && ViewportGeometry::isValidZoom(view->zoom)) {
        m_frame = PlaybackPresentation::projectEnvelopeCursor(
                PlaybackPresentation::envelopeCursor(m_position), view->bounds, view->zoom);
    }
    update();
}

QSGNode* EnvelopePlaybackItem::updatePaintNode(QSGNode* previous, UpdatePaintNodeData*) {
    if (!m_frame) {
        delete previous;
        return nullptr;
    }
    auto* node = static_cast<QSGGeometryNode*>(previous);
    if (node == nullptr) {
        node = new QSGGeometryNode();
        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 2);
        geometry->setDrawingMode(QSGGeometry::DrawLines);
        geometry->setVertexDataPattern(QSGGeometry::DynamicPattern);
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        node->setMaterial(new QSGFlatColorMaterial());
        node->setFlag(QSGNode::OwnsMaterial);
    }
    auto* geometry = node->geometry();
    auto* vertices = geometry->vertexDataAsPoint2D();
    vertices[0].set(m_frame->first.x, m_frame->first.y);
    vertices[1].set(m_frame->second.x, m_frame->second.y);
    geometry->setLineWidth(m_frame->lineWidth);
    geometry->markVertexDataDirty();
    auto* material = static_cast<QSGFlatColorMaterial*>(node->material());
    const auto colour = QColor::fromRgbF(m_frame->brightness, m_frame->brightness, m_frame->brightness, m_frame->opacity);
    if (material->color() != colour) {
        material->setColor(colour);
        node->markDirty(QSGNode::DirtyMaterial);
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}

}
