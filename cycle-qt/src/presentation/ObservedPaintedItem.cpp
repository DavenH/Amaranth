#include <QThread>

#include "ObservedPaintedItem.h"

namespace CycleQt {

ObservedPaintedItem::ObservedPaintedItem(QQuickItem* parent, const char* toolkitClass) :
        QQuickPaintedItem (parent)
    ,   m_toolkitClass    (toolkitClass) {
}

void ObservedPaintedItem::setSyncObservation(const GraphicPreparationObservation::Handle& observation) {
    Q_ASSERT(QThread::currentThread() == thread());
    m_syncObservation = observation;
}

QSGNode* ObservedPaintedItem::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) {
    // GUI execution is blocked. Only the copied handle is inspected here;
    // Qt retains every existing base-call read and painting operation.
    const auto observation = m_syncObservation;
    const GraphicPreparationObservation::Span span(observation,
            GraphicPreparationObservation::Phase::PaintedItemSync);
    return QQuickPaintedItem::updatePaintNode(oldNode, data);
}

}
