#include "Nodes/Trimesh/Dsp/TrimeshVoiceRasterizer.h"

#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"
#include "Nodes/Trimesh/Model/TrimeshMeshDeltaOverlay.h"

namespace CycleV2 {

void TrimeshVoiceRasterizer::prepare(const TrimeshConfiguration& configuration) {
    rasterizer.setGuideCurveProvider(configuration.guideCurveProvider.get());
    rasterizer.setCubeResolver(
            configuration.deltaOverlay.get(),
            configuration.deltaOverlay != nullptr ? &TrimeshMeshDeltaOverlay::resolveFromContext : nullptr);
    rasterizer.setDimensionality(
            configuration.dimensionCount, configuration.staticSlice.get(), MorphDimensions::Plane::YellowRed);
    rasterizer.setPrepareIntegrals(false);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(*configuration.mesh), { &state });
}

void TrimeshVoiceRasterizer::reset() {
    state.reset();
    rasterizer.orphanOldVerts();
}

void TrimeshVoiceRasterizer::setVoiceLifecycleSeed(uint32_t seed, int laneIndex) {
    rasterizer.updateOffsetSeeds(Rasterization::GuideCurveOffsetSeeds::unisonLane(seed, laneIndex));
}

}
