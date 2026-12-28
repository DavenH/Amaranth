#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <Util/Arithmetic.h>

#include "VisualDsp.h"
#include "VisualDsp/UnisonPhaseColumnRenderer.h"
#include "../App/CycleMorphDocument.h"
#include "../App/EnvRasterizerServices.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../Curve/Rasterization/Rasterizer/TimeColumnRasterizer.h"
#include "../Util/CycleEnums.h"

void VisualDsp::calcTimeDomain(int numColumns, const Preparation& preparation) {
    checkTimeColumns(numColumns);

    MeshLibrary::LayerGroup& timeGroup = meshLib->getLayerGroup(LayerGroups::GroupTime);
    auto& morph = getObj(CycleMorphDocument);

    int nextPow2   = preEnvCols.front().size();
    int memorySize = nextPow2 * (timeGroup.size() + 2);

    float modTime = morph.getValue(Vertex::Time);
    double modPan = getObj(CycleMorphDocument).pan();

    int stage           = getSetting(ViewStage);
    int reductionFactor = getSetting(ReductionFactor);
    int primeDim        = getSetting(CurrentMorphAxis);

    ScopedAlloc<Float32> memory(memorySize);

    Buffer<float> timeBuffer = memory.place(timeGroup.size() * nextPow2);
    Buffer<float> sumBuffer  = memory.place(nextPow2);
    Buffer<float> timeRamp   = memory.place(nextPow2);
    timeRamp.ramp();

    int timeInc = preparation.reduced[TimeStage] ? reductionFactor : 1;

    GraphicRasterizer::RenderState timeState;
    auto scopedState = timeRasterizer->preserveState(timeState);

    auto batchState = GraphicRasterizer::createAnalysisRenderState(
            GraphicRasterizer::Scaling::HalfBipolar,
            timeState.pos);
    batchState.pos.time = 0;

    timeRasterizer->restoreStateFrom(batchState);
    timeRasterizer->updateOffsetSeeds(
            timeGroup.size(),
            GuideCurveProvider::tableSize,
            Rasterization::GuideCurveSeed::visualization(0x54494d45u));

    int numActiveLayers = oscillatorLayers->activeCount(LayerGroups::GroupTime);

    if (numActiveLayers == 0) {
        ScopedLock sl(timeColumnLock);
        preEnvCols.clear();
        return;
    }

    std::vector<Rasterization::TimeColumnRasterizer::Layer> layers;
    layers.reserve(timeGroup.size());
    for (const auto& layer : timeGroup.layers) {
        layers.push_back({ layer.mesh, layer.props->active, layer.props->pan });
    }

    Cycle::Rasterization::TimeColumnRasterizer::Context context;
    context.layers = &layers;
    context.rasterizer = timeRasterizer;
    context.columns = &preEnvCols;
    context.zoomProgress = zoomProgress;
    context.layerBuffer = timeBuffer;
    context.sumBuffer = sumBuffer;
    context.numColumns = numColumns;
    context.numActiveLayers = numActiveLayers;
    context.timeIncrement = timeInc;
    context.primeDimension = primeDim;
    context.panelTime = modTime;
    context.panelPan = (float) modPan;
    context.useScratchTime = stage >= ViewStages::PostEnvelopes;
    context.resolveScratchTime = [this, &timeGroup](int layerIndex,
                                                    int sampleIndex,
                                                    float fallback,
                                                    float& scratchTime) {
        return getScratchTimeForLayer(
                timeGroup.layers[layerIndex].props,
                sampleIndex,
                fallback,
                scratchTime);
    };

    Cycle::Rasterization::TimeColumnRasterizer().render(context);
}

void VisualDsp::processFrequency(vector<Column>& columns, bool processUnison) {
    Cycle::Rasterization::UnisonPhaseColumnRenderer::Context context;
    context.meshLibrary = meshLib;
    context.pitchRasterizer = &getObj(EnvPitchRast).get();
    context.unison = unison;
    context.columns = &columns;
    context.numFftOrders = numFFTOrders;
    context.currentMorphAxis = getSetting(CurrentMorphAxis);
    context.processUnison = processUnison;
    context.interpolate = !timeRasterizer->isDetailReduced();
    context.lengthSeconds = getObj(SynthAudioSource).getVoiceLengthSeconds();
    context.time = getObj(CycleMorphDocument).getValue(Vertex::Time);
    context.panelPan = getObj(CycleMorphDocument).pan();

    Cycle::Rasterization::UnisonPhaseColumnRenderer().render(context);
}
