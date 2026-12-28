#include <QKeyEvent>

#include "WaveshaperPointInputItem.h"

namespace CycleQt {

WaveshaperPointInputItem::WaveshaperPointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

WaveshaperPointEditorModel* WaveshaperPointInputItem::model() const {
    return qobject_cast<WaveshaperPointEditorModel*>(targetObject());
}

void WaveshaperPointInputItem::setModel(WaveshaperPointEditorModel* model) {
    setTarget(model);
}

void WaveshaperPointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<WaveshaperPointEditorModel> source(model());
    handleEraseKey(event, [source] { return source && source->eraseSelected(); });
}

}
