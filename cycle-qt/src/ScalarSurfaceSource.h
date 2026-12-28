#pragma once

#include <memory>

#include <QObject>

#include <UI/Presentation/ScalarSurfacePresentation.h>

namespace CycleQt {

// Serialized GUI/control-thread boundary. The source publishes owning, immutable
// scalar recipes; reads and viewport navigation never evaluate heights or DSP.
class ScalarSurfaceSource : public QObject {
    Q_OBJECT

public:
    explicit ScalarSurfaceSource(QObject* parent = nullptr) : QObject(parent) {}

    virtual std::shared_ptr<const ScalarSurfacePresentation::Recipe> surfaceRecipe() const = 0;

Q_SIGNALS:
    void surfaceChanged();
};

}
