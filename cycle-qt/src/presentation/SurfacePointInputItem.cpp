#include <QKeyEvent>

#include "SurfacePointInputItem.h"

namespace CycleQt {

SurfacePointInputItem::SurfacePointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

SurfaceOverlayModel* SurfacePointInputItem::model() const {
    return qobject_cast<SurfaceOverlayModel*>(targetObject());
}

void SurfacePointInputItem::setModel(SurfaceOverlayModel* model) {
    setTarget(model);
}

void SurfacePointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<SurfaceOverlayModel> toolSource(model());
    if (handleToolKey(event, [toolSource](int tool) { return toolSource && toolSource->selectTool(tool); },
            [toolSource] { return toolSource ? toolSource->tool() : -1; })) {
        return;
    }
    const QPointer<SurfaceOverlayModel> source(capturedToken() != 0
            ? qobject_cast<SurfaceOverlayModel*>(capturedObject()) : model());
    if (handleConnectKey(event, [source] { return source && source->connectSelected(); })) {
        return;
    }
    if (handleExtrudeKey(event, [source] { return source && source->extrudeSelected(); })) {
        return;
    }
    handleEraseKey(event, [source] { return source && source->eraseSelected(); });
}

}
