#include <Util/CycleEnums.h>

#include "Envelope3D.h"
#include "Envelope2D.h"
#include "../../Inter/EnvelopeInter3D.h"
#include "../../Curve/Rasterization/Rasterizer/E3Rasterizer.h"
#include "../Presentation/EnvelopeSurfacePresentation.h"

Envelope3D::Envelope3D(SingletonRepo* repo) :
        Panel3D(repo, "Envelope3D", this, UpdateSources::SourceEnvelope3D, false, true)
    ,   SingletonAccessor(repo, "Envelope3D") {
    EnvelopeSurfacePresentation::readPalette(gradient);
    createNameImage(EnvelopeSurfacePresentation::title());
}

void Envelope3D::buttonClicked(Button* button) {
}

Buffer<float> Envelope3D::getColumnArray() {
    return Buffer(getObj(E3Rasterizer).getArray());
}

const vector<Column>& Envelope3D::getColumns() {
    return getObj(E3Rasterizer).getColumns();
}

CriticalSection& Envelope3D::getGridLock() {
    return getObj(E3Rasterizer).getArrayLock();
}

void Envelope3D::init() {
    Panel3D::init();
    interactor3D = &getObj(EnvelopeInter3D);
    setInteractor(interactor3D);
    auto* rasterizer = &getObj(E3Rasterizer);
    interactor3D->setRasterizer(rasterizer);
}
