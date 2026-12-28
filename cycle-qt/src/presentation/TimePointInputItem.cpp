#include <QKeyEvent>

#include "TimePointInputItem.h"

namespace CycleQt {

TimePointInputItem::TimePointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

TimePointEditorModel* TimePointInputItem::model() const {
    return qobject_cast<TimePointEditorModel*>(targetObject());
}

void TimePointInputItem::setModel(TimePointEditorModel* model) {
    setTarget(model);
}

void TimePointInputItem::keyPressEvent(QKeyEvent* event) {
    event->ignore();
    const QPointer<TimePointEditorModel> toolSource(model());
    if (handleToolKey(event, [toolSource](int tool) {
        return toolSource && toolSource->selectTool(tool);
    }, [toolSource] { return toolSource ? toolSource->tool() : -1; })) {
        return;
    }
    if (!hasActiveFocus() || !model() || event->modifiers() != Qt::NoModifier) {
        return;
    }
    const QPointer<TimePointEditorModel> source(capturedToken() != 0
            ? qobject_cast<TimePointEditorModel*>(capturedObject()) : model());
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_A) {
        event->setAccepted(source && source->clearSelection(capturedToken()));
        return;
    }
    handleEraseKey(event, [source] { return source && source->eraseSelected(); });
}

}
