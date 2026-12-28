#include <App/CycleLayerGroups.h>
#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPolicies.h>
#include <Definitions.h>
#include <UI/VisualDsp.h>

#include "GraphicRasterizer.h"

GraphicRasterizer::GraphicRasterizer(
        SingletonRepo* repo,
        const String& name,
        int layerGroup,
        bool cyclic,
        float margin) :
        SingletonAccessor(repo, name)
    ,   Rasterization::GraphicRasterizer(cyclic, margin)
    ,   layerGroup(layerGroup) {
    addListener(this);
}

void GraphicRasterizer::pullModPositionAndAdjust() {
    setMorphPosition(Cycle::Rasterization::GraphicMorphPositionPolicy().resolve(captureMorphContext()));
}

Cycle::Rasterization::GraphicMorphPositionPolicy::Context GraphicRasterizer::captureMorphContext() {
    Cycle::Rasterization::GraphicMorphPositionPolicy::Context context;
    context.panelMorph = getObj(CycleMorphDocument).getMorphPosition();
    context.layerGroup = layerGroup;
    context.currentMorphAxis = getSetting(CurrentMorphAxis);

    MeshLibrary::Properties* props = getObj(MeshLibrary).getCurrentProps(layerGroup);

    if (props == nullptr || props->scratchChan == CommonEnums::Null) {
        return context;
    }

    context.scratchChannel = props->scratchChan;
    refreshScratchPosition(context);
    return context;
}

void GraphicRasterizer::refreshScratchPosition(Cycle::Rasterization::GraphicMorphPositionPolicy::Context& context) {
    if (context.scratchChannel == CommonEnums::Null) {
        return;
    }
    const bool morphAxis = context.currentMorphAxis == Vertex::Time
            || context.currentMorphAxis == Vertex::Red || context.currentMorphAxis == Vertex::Blue;
    const float position = morphAxis ? context.panelMorph[context.currentMorphAxis].getTargetValue() : 0.f;
    context.scratchPosition = getObj(VisualDsp).getScratchPosition(context.scratchChannel, position);
}

void GraphicRasterizer::updateGeometry() {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::updateGeometry();
}

void GraphicRasterizer::updateGeometry(Mesh* mesh, float oscPhase) {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::updateGeometry(mesh, oscPhase);
}

void GraphicRasterizer::updateWaveform() {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::updateWaveform();
}

void GraphicRasterizer::updateWaveform(Mesh* mesh, float oscPhase) {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::updateWaveform(mesh, oscPhase);
}

void GraphicRasterizer::renderGeometryOnly(float oscPhase) {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::renderGeometryOnly(oscPhase);
}

void GraphicRasterizer::renderGeometryOnly(Mesh* mesh, float oscPhase) {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::renderGeometryOnly(mesh, oscPhase);
}

void GraphicRasterizer::renderWaveformOnly(float oscPhase) {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::renderWaveformOnly(oscPhase);
}

void GraphicRasterizer::renderWaveformOnly(Mesh* mesh, float oscPhase) {
    prepareRequestForRender();
    Rasterization::GraphicRasterizer::renderWaveformOnly(mesh, oscPhase);
}

void GraphicRasterizer::prepareRequestForRender() {
    int currentMorphAxis = repo->get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentMorphAxis);
    setPrimaryViewDimension(
            Cycle::Rasterization::GraphicAxisPolicy().primaryViewDimension(currentMorphAxis));
}
