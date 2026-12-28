#pragma once

#include "AuthoredPointInputItem.h"
#include "../GuidePointEditorModel.h"

namespace CycleQt {

// Typed model binding and source-specific authoring keys over shared capture.
class GuidePointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::GuidePointEditorModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit GuidePointInputItem(QQuickItem* parent = nullptr);

    GuidePointEditorModel* model() const;
    void setModel(GuidePointEditorModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
