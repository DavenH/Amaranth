#pragma once

#include <memory>

#include <QObject>

#include <UI/Presentation/DepthLinePresentation.h>

namespace CycleQt {

// Owning local depth paths; toolkit reads never borrow meshes, guides or Scratch.
class DepthLineSource : public QObject {
    Q_OBJECT

public:
    struct State {
        bool visible { true };
        int pointSizeScale { 1 };
        float interceptScale { 1.f };
    };

    using QObject::QObject;
    virtual std::shared_ptr<const DepthLinePresentation::Prepared> preparedDepthLines() const = 0;
    virtual State presentationState() const = 0;

Q_SIGNALS:
    void changed();
};

}
