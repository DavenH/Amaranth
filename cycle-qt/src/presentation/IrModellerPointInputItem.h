#pragma once

#include "AuthoredPointInputItem.h"
#include "../IrModellerPointEditorModel.h"

namespace CycleQt {

// Literal IR model binding; the shared item retains physical capture and keys.
class IrModellerPointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::IrModellerPointEditorModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit IrModellerPointInputItem(QQuickItem* parent = nullptr);

    IrModellerPointEditorModel* model() const;
    void setModel(IrModellerPointEditorModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
