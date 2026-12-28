#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <Design/Updating/Updater.h>

#include "E3Rasterizer.h"
#include <Inter/EnvelopeInter2D.h>
#include <Inter/EnvelopeInter3D.h>
#include <UI/VertexPanels/Waveform3D.h>
#include <UI/VisualDsp.h>
#include <Util/CycleEnums.h>

E3Rasterizer::E3Rasterizer(SingletonRepo* repo)	:
        SingletonAccessor(repo, "E3Rasterizer")
    ,   Rasterization::EnvelopeMorphSurfaceRasterizer() {
}

void E3Rasterizer::init() {
}

int E3Rasterizer::getIncrement() {
    return EnvelopeSurfaceGraphicSource::increment(getObj(EnvelopeInter3D).isDetailReduced());
}

void E3Rasterizer::performUpdate(UpdateType updateType) {
    if (updateType != Update) {
        return;
    }

    const int width = getObj(Waveform3D).getWindowWidthPixels();
    const ScopedLock lock(arrayLock);
    auto* mesh = width > 0 ? getObj(MeshLibrary).getCurrentMesh(getObj(EnvelopeInter2D).layerType) : nullptr;
    EnvelopeSurfaceGraphicSource::prepareGrid(getObj(VisualDsp), *this, grid, mesh,
            width, getConstant(EnvResolution), getObj(EnvelopeInter3D).isDetailReduced(),
            getSetting(CurrentMorphAxis), getMorphPosition());
}
