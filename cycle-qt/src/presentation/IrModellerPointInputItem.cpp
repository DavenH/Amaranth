#include <QKeyEvent>

#include "IrModellerPointInputItem.h"

namespace CycleQt {

IrModellerPointInputItem::IrModellerPointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

IrModellerPointEditorModel* IrModellerPointInputItem::model() const {
    return qobject_cast<IrModellerPointEditorModel*>(targetObject());
}

void IrModellerPointInputItem::setModel(IrModellerPointEditorModel* model) {
    setTarget(model);
}

void IrModellerPointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<IrModellerPointEditorModel> source(model());
    handleEraseKey(event, [source] { return source && source->eraseSelected(); });
}

}
