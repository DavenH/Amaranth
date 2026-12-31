#pragma once

#include <Curve/GuideCurveTableDsp.h>

#include <App/MeshLibrary.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/Mesh.h>
#include <Obj/Ref.h>
#include <UI/Widgets/Knob.h>

#include "EffectPanel.h"
#include "../TourGuide.h"
#include "../Widgets/Controls/ControlsClient.h"
#include "../Widgets/Controls/LayerSelectionClient.h"
#include "../Widgets/Controls/MeshSelectionClient.h"
#include "../Widgets/Controls/MeshSelector.h"
#include "../Widgets/HSlider.h"

class MeshLibrary;

class GuideCurvePanel :
        public EffectPanel
    ,	public Slider::Listener
    ,	public Button::Listener
    ,   public MeshLibrary::Listener
    ,	public LayerSelectionClient
    ,	public MeshSelectionClient<Mesh>
    ,	public Savable
    ,	public TourGuide
    ,	public ControlsClient
    ,	public GuideCurveProvider
{
public:
    enum { tableSize = 8192, tableModulo = tableSize - 1 };

    explicit GuideCurvePanel(SingletonRepo* repo);

    bool isEffectEnabled() const override;
    bool setGuideBuffers();
    int getNumGuides();
    int guideSlotCount() const override { return (int) guideTables.size(); }
    int getTableDensity(int index) override;

    Mesh* getCurrentMesh() override;
    Component* getComponent(int which) override;

    void addNewLayer(bool doUpdate);
    void buttonClicked(Button* button) override;
    void doubleMesh() override;
    void enterClientLock() override;
    void effectiveMeshChanged(int layerGroup, Mesh* mesh) override;
    void exitClientLock() override;
    void init() override;
    void layerGroupAdded(int layerGroup) override;
    void layerChanged() override;
    void panelResized() override;
    void preDraw() override;
    void previewMesh(Mesh* mesh) override;
    void previewMeshEnded(Mesh* mesh) override;
    void rasterizeAllTables();
    void rasterizeTable();
    void reset() override;
    void setCurrentMesh(Mesh* mesh) override;
    void setMeshAndUpdate(Mesh *mesh);
    void showCoordinates() override;
    void sliderDragEnded(Slider* slider) override;
    void sliderDragStarted(Slider* slider) override;
    void sliderValueChanged(Slider* slider) override;
    void triggerButton(int id);
    void updateDspSync() override;
    void updateKnobsImplicit();

    int getLayerType() override { return layerType; }

    bool readXML(const XmlElement* element) override;
    void writeXML(XmlElement* element) const override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;

    float getTableValue(
            int guideIndex,
            float progress,
            const GuideCurveProvider::NoiseContext& context) override {
        if(! isPositiveAndBelow(guideIndex, (int) guideTables.size())) {
            return 0;
        }

        GuideCurveProps& props = guideTables[guideIndex];
        return GuideCurveTableDsp::tableValue(
                props.table,
                noiseArray,
                props.parameters(),
                progress,
                context);
    }

    Buffer<Float32> getTable(int index) override
    {
        if(index < 0) {
            return Buffer<Float32>();
        }

        if(index >= (int) guideTables.size()) {
            return Buffer<Float32>();
        }

        return guideTables[index].table;
    }

    void sampleScaled(int index, Buffer<float> dest, const NoiseContext& context, float gain) override;
    void sampleDownAddNoise(int index, Buffer<float> dest,
                            const GuideCurveProvider::NoiseContext& context) override;

private:
    class GuideCurveProps
    {
    public:
        GuideCurveProps(GuideCurvePanel* pnl, int idx,
                    float noiseLevel, float offsetLevel, float phaseLevel,
                    int seed) :
            noiseLevel(noiseLevel),
            vertOffsetLevel(offsetLevel),
            phaseOffsetLevel(phaseLevel),
            seed(seed),
            panel(pnl)
        {
        }

        int seed;
        float noiseLevel, vertOffsetLevel, phaseOffsetLevel;
        Ref<GuideCurvePanel> panel;
        Buffer<Float32> table;
        PreparedGuideCurveTable prepared;

        GuideCurveTableParameters parameters() const {
            return { noiseLevel, vertOffsetLevel, phaseOffsetLevel, seed };
        }
    };

    float samplingInterval;
    ScopedAlloc<float> pendingTable;
    PreparedGuideCurveTable pendingProducts;

    Ref<MeshLibrary> meshLib;

    ScopedAlloc<Float32> constMemory;
    ScopedAlloc<Float32> dynMemory;
    Buffer<float> noiseArray;
    Buffer<float> phaseMoveBuffer;
    vector<GuideCurveProps> guideTables;

    std::unique_ptr<MeshSelector<Mesh> > meshSelector;

    HSlider noise;
    HSlider vertOffset;
    HSlider phaseOffset;

    bool ensureGuideTableCount();
};
