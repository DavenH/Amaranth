#include <QKeyEvent>

#include "SpectrumPointInputItem.h"

namespace CycleQt {

SpectrumPointInputItem::SpectrumPointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

SpectrumOverlayModel* SpectrumPointInputItem::model() const {
    return qobject_cast<SpectrumOverlayModel*>(targetObject());
}

void SpectrumPointInputItem::setModel(SpectrumOverlayModel* model) {
    setTarget(model);
}

void SpectrumPointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<SpectrumOverlayModel> source(model());
    if (handleToolKey(event, [source](int tool) {
        return source && source->selectTool(tool);
    }, [source] { return source ? source->tool() : -1; })) {
        return;
    }
    const QPointer<SpectrumOverlayModel> captured(capturedToken() != 0
            ? qobject_cast<SpectrumOverlayModel*>(capturedObject()) : model());
    handleEraseKey(event, [captured] { return captured && captured->eraseSelected(); });
}

}
