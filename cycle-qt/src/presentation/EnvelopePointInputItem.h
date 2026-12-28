#pragma once

#include "AuthoredPointInputItem.h"
#include "../EnvelopePointSelectionModel.h"

namespace CycleQt {

// Typed model binding and source-specific authoring keys over shared capture.
class EnvelopePointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::EnvelopePointSelectionModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit EnvelopePointInputItem(QQuickItem* parent = nullptr);

    EnvelopePointSelectionModel* model() const;
    void setModel(EnvelopePointSelectionModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
