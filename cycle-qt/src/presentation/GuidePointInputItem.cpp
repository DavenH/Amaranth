#include <QKeyEvent>

#include "GuidePointInputItem.h"

namespace CycleQt {

GuidePointInputItem::GuidePointInputItem(QQuickItem* parent) : AuthoredPointInputItem(parent) {
}

GuidePointEditorModel* GuidePointInputItem::model() const {
    return qobject_cast<GuidePointEditorModel*>(targetObject());
}

void GuidePointInputItem::setModel(GuidePointEditorModel* model) {
    setTarget(model);
}

void GuidePointInputItem::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape && hasActiveFocus() && model()) {
        const QPointer<GuidePointEditorModel> source(capturedToken() != 0
                ? qobject_cast<GuidePointEditorModel*>(capturedObject()) : model());
        const auto stamp = captureStamp();
        const QPointer<GuidePointInputItem> alive(this);
        const bool accepted = source && source->escape(capturedToken());
        event->setAccepted(accepted);
        if (alive && accepted && captureUnchanged(stamp) && !middleActive() && (!source || !source->editing())) {
            clearCapture();
        }
        return;
    }
    event->ignore();
    if (event->key() == Qt::Key_A && hasActiveFocus() && model() && event->modifiers() == Qt::NoModifier) {
        const QPointer<GuidePointEditorModel> source(capturedToken() != 0
                ? qobject_cast<GuidePointEditorModel*>(capturedObject()) : model());
        event->setAccepted(source && source->deselectAll(capturedToken()));
        return;
    }
    const QPointer<GuidePointEditorModel> toolSource(model());
    if (handleToolKey(event, [toolSource](int tool) {
        return toolSource && toolSource->selectTool(tool);
    }, [toolSource] { return toolSource ? toolSource->tool() : -1; })) {
        return;
    }
    const QPointer<GuidePointEditorModel> source(model());
    handleEraseKey(event, [source] { return source && source->eraseSelected(); });
}

}
