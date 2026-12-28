#include <QKeyEvent>

#include "EnvelopeSurfacePointInputItem.h"

namespace CycleQt {

EnvelopeSurfacePointInputItem::EnvelopeSurfacePointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

EnvelopeSurfaceOverlayModel* EnvelopeSurfacePointInputItem::model() const {
    return qobject_cast<EnvelopeSurfaceOverlayModel*>(targetObject());
}

void EnvelopeSurfacePointInputItem::setModel(EnvelopeSurfaceOverlayModel* model) {
    setTarget(model);
}

void EnvelopeSurfacePointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<EnvelopeSurfaceOverlayModel> toolSource(model());
    if (handleToolKey(event, [toolSource](int tool) { return toolSource && toolSource->selectTool(tool); },
            [toolSource] { return toolSource ? toolSource->tool() : -1; })) {
        return;
    }
    const QPointer<EnvelopeSurfaceOverlayModel> source(capturedToken() != 0
            ? qobject_cast<EnvelopeSurfaceOverlayModel*>(capturedObject()) : model());
    if (handleConnectKey(event, [source] { return source && source->connectSelected(); })) {
        return;
    }
    if (handleExtrudeKey(event, [source] { return source && source->extrudeSelected(); })) {
        return;
    }
    handleEraseKey(event, [source] { return source && source->eraseSelected(); });
}

}
