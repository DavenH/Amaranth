#pragma once

#include <memory>

#include <App/MeshLibrary.h>
#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>
#include <Obj/Ref.h>
#include <UI/ParameterGroup.h>
#include <UI/Widgets/IconButton.h>
#include <UI/Widgets/InsetLabel.h>

#include "../TourGuide.h"
#include "../Widgets/Controls/ControlsPanel.h"
#include "../Widgets/Controls/TitleBackingCont.h"
#include "../VertexPanels/EffectPanel.h"
#include "../../Audio/Effects/WaveShaper.h"
#include "../../App/CycleEffectsDocument.h"
#include "../../Util/CycleEnums.h"

template<class Mesh> class MeshSelector;
class WaveshaperMeshSelectionClient;

class WaveshaperUI :
        public EffectPanel
    ,	public Button::Listener
    ,	public ComboBox::Listener
    ,	public ParameterGroup::Worker
    ,	public Savable
    ,	public TourGuide
    ,   public MeshLibrary::Listener
    ,   private CycleEffectsDocument::Listener {
public:
    explicit WaveshaperUI(SingletonRepo* repo);
    ~WaveshaperUI() override;

    void init() override;

    /* Accessors */
    String getKnobName(int index) const;
    void setEffectEnabled(bool enabled);
    bool isEffectEnabled() const override { return waveshaper->isEnabled(); }
    bool isCurrentMeshActive() override { return isEffectEnabled(); }
    ControlsPanel* getControlsPanel() 	{ return &controls; }

    /* UI */
    void preDraw() override;
    void postCurveDraw() override;
    void showCoordinates() override;
    void panelResized() override;

    void doGlobalUIUpdate(bool force) override;
    void reduceDetail() override;
    void restoreDetail() override;
    bool updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) override;
    void updateDspSync() override;
    VertexTransformReplay captureTransformReplay() override;
    void doLocalUIUpdate() override;
    bool shouldTriggerGlobalUpdate(Slider* slider) override;

    /* Events */
    void buttonClicked(Button* button) override;
    void comboBoxChanged(ComboBox* box) override;
    void exitClientLock();
    void enterClientLock();

    /* Persistence */
    void writeXML(XmlElement* element) const override;
    bool readXML(const XmlElement* element) override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;
    void refreshParameterDisplays();

    /* Mesh selection */
    void setMeshAndUpdate	(Mesh* mesh);
    void previewMesh		(Mesh* mesh);
    void previewMeshEnded	(Mesh* oldMesh);
    void retirePreview();
    bool canPasteMesh(const MeshLibrary& library) const;
    void effectiveMeshChanged(int layerGroup, Mesh* mesh) override;

    Component* getComponent(int which) override;
    CriticalSection& getClientLock();

    int getUpdateSource() override { return UpdateSources::SourceWaveshaper; }

private:
    void effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) override;
    static const int oversampFactors[5];

    InsetLabel 		title;
    ControlsPanel 	controls;
    TitleBacking 	titleBacking;
    IconButton 		enabledButton;
    ComboBox 		oversampleBox;

    Ref<Waveshaper> waveshaper;
    std::unique_ptr<WaveshaperMeshSelectionClient> selectionClient;
    std::unique_ptr<MeshSelector<Mesh> > selector;

    Label nameLabel;
    Label nameLabelA;
    Label oversampLabel;
    Label labels[Waveshaper::numWaveshaperParams];
    std::unique_ptr<MeshLibrary::ListenerSubscription> meshSubscription;
    std::unique_ptr<CycleEffectsDocument::Subscription> documentSubscription;

    JUCE_DECLARE_WEAK_REFERENCEABLE(WaveshaperUI)
};
