#pragma once

#include <App/Doc/ParameterValueCodec.h>
#include <App/SingletonAccessor.h>
#include <Design/Updating/Updateable.h>
#include <Obj/Ref.h>

#include "GuilessEffect.h"
#include "../../App/UnisonEditorState.h"
#include "../Widgets/Controls/LayerAddRemover.h"
#include "../Widgets/Controls/SelectorPanel.h"

class Unison;
class Effect;

class UnisonUI :
        public GuilessEffect
    ,   public ComboBox::Listener
    ,   private CycleEffectsDocument::Listener {
public:
    class VoiceSelector : public SelectorPanel {
    public:
        VoiceSelector(SingletonRepo* repo, UnisonUI* panel) :
                SelectorPanel (repo)
            ,   panel         (panel) {
        }

        int getSize() override;
        int getCurrentIndexExternal() override;
        void selectionChanged() override;
        void rowClicked(int row) override;

        Ref<UnisonUI> panel;
    };

    UnisonUI(SingletonRepo* repo, Effect* effect);
    ~UnisonUI() override = default;

    Array<Rectangle<int>> getOutlinableRects() override;
    Array<int> getApplicableKnobs() override;
    bool isGroupMode() const;
    int getCurrentIndex();
    void modeChanged(bool updateAudio, bool graphicUpdate);
    void reconcileLoadedState(bool sendUIUpdate);
    void updateSelection();
    void setExtraTitleElements(Rectangle<int>& r) override;
    void setExtraRightElements(Rectangle<int>& r) override;

    bool isEffectEnabled() const override;
    void setEffectEnabled(bool enabled, bool sendUIUpdate, bool sendDspUpdate) override;
    bool updateDsp(int index, double value, bool doFurtherUpdate) override;
    void comboBoxChanged(ComboBox* box) override;
    void buttonClicked(Button* button) override;
    void triggerModeChanged(bool group);
    String getKnobName(int index) const override;
    Component* getComponent(int which) override;

    void init() override;
    void writeXML(XmlElement* registry) const override;
    bool readXML(const XmlElement* registry) override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;

    enum UniMode { Group = 1, Single };

private:
    class SelectedVoiceValues : public ParameterValueCodec::Values {
    public:
        explicit SelectedVoiceValues(UnisonUI& panel) : panel(panel) {
        }

        int parameterCount() const override;
        double parameterValue(int index) const override;

    private:
        UnisonUI& panel;
    };

    void effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) override;
    void refreshSelectedVoiceDisplays();
    void refreshParameterDisplays();
    void refreshModeDisplay();

    Unison* unison;
    UnisonEditorState editorState;
    SelectedVoiceValues selectedVoiceValues;
    ComboBox modeBox;
    VoiceSelector voiceSelector;
    LayerAddRemover addRemover;
    std::unique_ptr<CycleEffectsDocument::Subscription> documentSubscription;
};
