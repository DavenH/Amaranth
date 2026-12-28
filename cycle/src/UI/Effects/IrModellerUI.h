#pragma once

#include <functional>

#include <App/MeshLibrary.h>
#include <App/Doc/Savable.h>
#include <Obj/Ref.h>
#include <UI/ParameterGroup.h>
#include <UI/Widgets/IconButton.h>
#include <UI/Widgets/InsetLabel.h>

#include "../TourGuide.h"
#include "../Widgets/Controls/ControlsClient.h"
#include "../Widgets/Controls/Spacers.h"
#include "../Widgets/Controls/TitleBackingCont.h"
#include "../Widgets/Controls/PanelControls.h"
#include "../VertexPanels/EffectPanel.h"
#include "../../Audio/Effects/IrModeller.h"
#include "../../App/CycleEffectsDocument.h"

template<class Mesh> class MeshSelector;
class IrModellerMeshSelectionClient;
class PulloutComponent;
class RetractableCallout;
class IrModeller;
class ConvTest;
class SingletonRepo;
class Knob;

class IrModellerUI:
        public Savable
    ,	public TourGuide
    ,	public ControlsClient
    ,	public Button::Listener
    ,	public EffectPanel
    ,	public ParameterGroup::Worker
    ,   public MeshLibrary::Listener
    ,   private CycleEffectsDocument::Listener {
public:
    explicit IrModellerUI(SingletonRepo* repo);
    ~IrModellerUI() override;

    void init() override;
    void initControls();

    /* Accessors */
    String getKnobName(int index) const;
    bool isEffectEnabled() const override { return irModeller->willBeEnabled(); }
    bool isCurrentMeshActive() override { return isEffectEnabled(); }
    void setEffectEnabled(bool value);

    /* UI */
    void preDraw() override;
    void postCurveDraw() override;
    void panelResized() override;
    void showCoordinates() override;
    void doGlobalUIUpdate(bool force) override;
    void doLocalUIUpdate() override;
    void reduceDetail() override;
    void restoreDetail() override;
    void updateDspSync() override;
    VertexTransformReplay captureTransformReplay() override;
    std::function<void()> captureScalarPreparation() override;
    bool updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) override;
    bool shouldTriggerGlobalUpdate(Slider* slider) override;
    bool paramTriggersAggregateUpdate(int knobIndex);

    /* Events */
    void buttonClicked(Button* button) override;
    void setWaveImpulsePath(const String& filename);
    void refreshParameterDisplays();
    void modelLoadedWave();
    void loadWaveFile();
    void deconvolve();

    /* Persistence */
    void writeXML(XmlElement* registryElem) const override;
    bool readXML(const XmlElement* registryElem) override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;

    /* Mesh selection */
    void previewMesh(Mesh* mesh);
    void previewMeshEnded(Mesh* oldMesh);
    void retirePreview();
    bool canPasteMesh(const MeshLibrary& library) const;
    void effectiveMeshChanged(int groupId, Mesh* mesh) override;
    void setMeshAndUpdate(Mesh* mesh, bool doRepaint = true);

    void exitClientLock();
    void enterClientLock();
    void doZoomAction(int action);

    void createScales() override;
    void drawScales() override;

    /* Tutorial */
    Component* getComponent(int which) override;

private:
    void effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) override;
    Ref<IrModeller> irModeller;
    std::unique_ptr<MeshLibrary::ListenerSubscription> meshSubscription;
    std::unique_ptr<CycleEffectsDocument::Subscription> documentSubscription;
    std::unique_ptr<IrModellerMeshSelectionClient> selectionClient;
    std::unique_ptr<MeshSelector<Mesh>> selector;

    int displayedImpulseLength {};

    IconButton openWave;
    IconButton removeWave;
    IconButton modelWave;

    IconButton impulseMode;
    IconButton freqMode;
    IconButton attkZoomIcon;
    IconButton zoomOutIcon;

    Label bufSizeLabel;
    Label nameLabel;
    Label nameLabelA;
    Label labels[IrModeller::numTubeParams];

    Ref<HSlider> lengthSlider;
    Ref<HSlider> gainSlider;
    Ref<HSlider> hpSlider;

    ClearSpacer spacer8;
    ClearSpacer spacer2;

    std::unique_ptr<PulloutComponent> wavePO;
    std::unique_ptr<PulloutComponent> zoomPO;
    std::unique_ptr<PulloutComponent> modePO;

    std::unique_ptr<RetractableCallout> waveCO;
    std::unique_ptr<RetractableCallout> zoomCO;
    std::unique_ptr<RetractableCallout> modeCO;

    InsetLabel title;
    TitleBacking titleBacking;

    friend class ConvTest;
    JUCE_DECLARE_WEAK_REFERENCEABLE(IrModellerUI)
};
