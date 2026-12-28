#pragma once

#include <memory>

#include <QObject>

#include <UI/Presentation/ColumnSurfacePresentation.h>

namespace CycleQt {

// GUI/control-thread boundary. Implementations project their already-prepared
// owning columns; navigation must not prepare DSP or reread numerical resources.
// A bounded live display fact may be read through a lifetime-checked provider.
// The returned immutable product owns everything a render thread may inspect.
class ColumnSurfaceSource : public QObject {
    Q_OBJECT

public:
    explicit ColumnSurfaceSource(QObject* parent = nullptr) : QObject(parent) {}

    virtual std::shared_ptr<const ColumnSurfacePresentation::Product> projectSurface(
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) = 0;

Q_SIGNALS:
    void columnsChanged();
};

}
