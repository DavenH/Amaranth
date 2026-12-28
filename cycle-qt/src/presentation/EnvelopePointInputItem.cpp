#include <QKeyEvent>

#include "EnvelopePointInputItem.h"

namespace CycleQt {

EnvelopePointInputItem::EnvelopePointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

EnvelopePointSelectionModel* EnvelopePointInputItem::model() const {
    return qobject_cast<EnvelopePointSelectionModel*>(targetObject());
}

void EnvelopePointInputItem::setModel(EnvelopePointSelectionModel* model) {
    setTarget(model);
}

void EnvelopePointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<EnvelopePointSelectionModel> source(model());
    if (handleToolKey(event, [source](int tool) { return source && source->selectTool(tool); },
            [source] { return source ? source->tool() : -1; })) {
        return;
    }
    if (!hasActiveFocus() || !model() || event->modifiers() != Qt::NoModifier) {
        return;
    }
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_A) {
        event->setAccepted(source->deselectAll());
    } else if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        event->setAccepted(source->eraseSelected());
    }
}

}
