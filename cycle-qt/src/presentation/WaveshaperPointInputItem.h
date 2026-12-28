#pragma once

#include "AuthoredPointInputItem.h"
#include "../WaveshaperPointEditorModel.h"

namespace CycleQt {

class WaveshaperPointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveshaperPointEditorModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit WaveshaperPointInputItem(QQuickItem* parent = nullptr);

    WaveshaperPointEditorModel* model() const;
    void setModel(WaveshaperPointEditorModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
