#pragma once

#include <memory>

#include <QObject>
#include <QString>

#include <UI/Presentation/AxeOverlayPresentation.h>
#include <UI/Presentation/CurvePresentation.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>
#include <UI/Presentation/PencilPathPresentation.h>

namespace CycleQt {

struct PointOverlayProduct {
    std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
    std::shared_ptr<const PointOverlayPresentation::Selection> selection;
    std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay;
    std::shared_ptr<const PencilPathPresentation::State> pencilPath;
    std::optional<AxeOverlayPresentation::Line> axePreview;
    qulonglong geometryRevision {};
    qulonglong selectionRevision {};
    bool visible {};
    int pointSizeScale { 1 };
    float interceptScale { 1.f };
};

// GUI-owned publications contain no borrowed mesh or rasterizer pointers.
class PointOverlaySource : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString authoringKeys READ authoringKeys CONSTANT)

public:
    using QObject::QObject;
    virtual std::shared_ptr<const PointOverlayProduct> snapshot() const = 0;
    QString authoringKeys() const { return QString::fromUtf8(CurvePresentation::authoringKeys(false).toRawUTF8()); }

Q_SIGNALS:
    void changed();

protected:
    void publishAxePreview(std::shared_ptr<const PointOverlayProduct>& product,
                           std::optional<AxeOverlayPresentation::Line> preview);
};

}
