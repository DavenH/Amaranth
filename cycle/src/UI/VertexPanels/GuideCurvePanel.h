#pragma once

#include <memory>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <Curve/Mesh/Mesh.h>
#include <Obj/Ref.h>
#include <UI/Widgets/Knob.h>

#include "../../Audio/GuideCurveLevelState.h"
#include "../../App/GuideLayerMembership.h"
#include "EffectPanel.h"
#include "../TourGuide.h"
#include "../Widgets/Controls/ControlsClient.h"
#include "../Widgets/Controls/LayerSelectionClient.h"
#include "../Widgets/HSlider.h"

class GuideMeshSelectionClient;
template<class MeshType> class MeshSelector;

class GuideCurvePanel :
        public EffectPanel
    ,   public Slider::Listener
    ,   public Button::Listener
    ,   public MeshLibrary::Listener
    ,   public Document::Listener
    ,   public LayerSelectionClient
    ,   public TourGuide
    ,   public ControlsClient {
public:
    explicit GuideCurvePanel(SingletonRepo* repo);
    ~GuideCurvePanel() override;

    bool isEffectEnabled() const override;
    Mesh* getCurrentMesh();
    Component* getComponent(int which) override;

    void buttonClicked(Button* button) override;
    void enterClientLock();
    void effectiveMeshChanged(int layerGroup, Mesh* mesh) override;
    void effectiveMeshChanged(int layerGroup, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void exitClientLock();
    void init() override;
    void layerChanged() override;
    void preDraw() override;
    void previewMesh(Mesh* mesh);
    void previewMeshEnded(Mesh* mesh);
    void prepareForPopup();
    void retirePreview();
    void rasterizeAllTables();
    void rasterizeTable();
    void reset() override;
    void setMeshAndUpdate(Mesh* mesh);
    void showCoordinates() override;
    void sliderDragEnded(Slider* slider) override;
    void sliderDragStarted(Slider* slider) override;
    void sliderValueChanged(Slider* slider) override;
    void triggerButton(int id);
    void updateDspSync() override;
    VertexTransformReplay captureTransformReplay() override;
    void updateKnobsImplicit();
    void documentAboutToLoad() override;
    void documentHasLoaded() override;

    int getLayerType() override { return layerType; }

private:
    GuideLayerMembership::Result changeMembership(bool adding);
    bool levelGestureActive {};
    GuideCurveLevelState::Target levelTarget;
    Ref<MeshLibrary> meshLib;
    std::unique_ptr<GuideMeshSelectionClient> selectionClient;
    std::unique_ptr<MeshSelector<Mesh>> meshSelector;

    HSlider noise;
    HSlider vertOffset;
    HSlider phaseOffset;

    JUCE_DECLARE_WEAK_REFERENCEABLE(GuideCurvePanel)
};
