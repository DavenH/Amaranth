#pragma once

#include <App/SingletonAccessor.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPolicies.h>
#include <Curve/Rasterization/Rasterizer/GraphicMeshRasterizer.h>
#include <Updating/DynamicDetailUpdater.h>

class GraphicRasterizer :
        public DynamicDetailUpdateable
    ,   public virtual SingletonAccessor
    ,   public Rasterization::GraphicRasterizer {
public:
    GraphicRasterizer(
            SingletonRepo* repo,
            const String& name,
            int layerGroup,
            bool cyclic,
            float margin);

    const Mesh* boundMesh() const { return mesh; }
    void pullModPositionAndAdjust();
    Cycle::Rasterization::GraphicMorphPositionPolicy::Context captureMorphContext();
    void refreshScratchPosition(Cycle::Rasterization::GraphicMorphPositionPolicy::Context& context);

    void updateGeometry() override;
    void updateGeometry(Mesh* mesh, float oscPhase = 0.f);
    void updateWaveform() override;
    void updateWaveform(Mesh* mesh, float oscPhase = 0.f);
    void renderGeometryOnly(float oscPhase = 0.f);
    void renderGeometryOnly(Mesh* mesh, float oscPhase = 0.f);
    void renderWaveformOnly(float oscPhase = 0.f);
    void renderWaveformOnly(Mesh* mesh, float oscPhase = 0.f);
    void reset() override { cleanUp(); }

private:
    void prepareRequestForRender();

    int layerGroup;
};

using TimeRasterizer = GraphicRasterizer;
using SpectRasterizer = GraphicRasterizer;
using PhaseRasterizer = GraphicRasterizer;
