#pragma once

#include <QQuickPaintedItem>

#include <Updating/GraphicPreparationObservation.h>

namespace CycleQt {

// Toolkit forwarding only. Concrete leaves retain every existing paint decision.
class ObservedPaintedItem : public QQuickPaintedItem {
public:
    ObservedPaintedItem(QQuickItem* parent, const char* toolkitClass);

    const char* toolkitClass() const { return m_toolkitClass; }
    // One exclusive GUI observer. Detach before item/window teardown; attaching
    // does not dirty or prepare the leaf.
    void setSyncObservation(const GraphicPreparationObservation::Handle& observation);

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    const char* m_toolkitClass;
    GraphicPreparationObservation::Handle m_syncObservation;
};

}
