#pragma once

#include "AuthoredPointInputItem.h"
#include "../SpectrumOverlayModel.h"

namespace CycleQt {

// Typed Spectrum binding; shared input owns capture and quiet retirement.
class SpectrumPointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::SpectrumOverlayModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit SpectrumPointInputItem(QQuickItem* parent = nullptr);

    SpectrumOverlayModel* model() const;
    void setModel(SpectrumOverlayModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
