#pragma once

#include "AuthoredPointInputItem.h"
#include "../TimePointEditorModel.h"

namespace CycleQt {

// Typed model binding and source-specific authoring keys over shared capture.
class TimePointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::TimePointEditorModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit TimePointInputItem(QQuickItem* parent = nullptr);

    TimePointEditorModel* model() const;
    void setModel(TimePointEditorModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
