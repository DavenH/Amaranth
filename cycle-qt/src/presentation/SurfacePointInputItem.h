#pragma once

#include "AuthoredPointInputItem.h"
#include "../SurfaceOverlayModel.h"

namespace CycleQt {

// Typed surface selection binding over the shared physical capture lifecycle.
class SurfacePointInputItem : public AuthoredPointInputItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::SurfaceOverlayModel* model READ model WRITE setModel NOTIFY modelChanged)

public:
    explicit SurfacePointInputItem(QQuickItem* parent = nullptr);

    SurfaceOverlayModel* model() const;
    void setModel(SurfaceOverlayModel* model);

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

}
