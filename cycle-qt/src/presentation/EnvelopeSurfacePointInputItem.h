#pragma once

#include "AuthoredPointInputItem.h"
#include "../EnvelopeSurfaceOverlayModel.h"

namespace CycleQt {

// Typed E3 binding; the shared item owns physical capture and event handling.
class EnvelopeSurfacePointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::EnvelopeSurfaceOverlayModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit EnvelopeSurfacePointInputItem(QQuickItem* parent = nullptr);

    EnvelopeSurfaceOverlayModel* model() const;
    void setModel(EnvelopeSurfaceOverlayModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
