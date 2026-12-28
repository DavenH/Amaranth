#pragma once

#include <memory>

#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>
#include <Obj/Ref.h>
#include <UI/ParameterGroup.h>
#include <UI/Widgets/IconButton.h>
#include <UI/Widgets/InsetLabel.h>
#include "JuceHeader.h"

#include "../TourGuide.h"
#include "../../App/CycleEffectsDocument.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Util/CycleEnums.h"

class Effect;
class EffectParameterState;

class GuilessEffect :
        public juce::Component
    ,	public Button::Listener
    ,	public Savable
    ,	public TourGuide
    ,	public SingletonAccessor
    ,	public ParameterGroup::Worker
{
public:
    GuilessEffect(const String& name, const String& displayName, int numParams,
                  SingletonRepo* repo, Effect* effect, int fxEnum, int source = UpdateSources::SourceNull);

    ~GuilessEffect() override = default;

    void init() override;

    /* UI */
    void paint(Graphics& g) override;
    virtual void layoutKnobs(Rectangle<int> rect, Array<int>& knobIdcs, int knobSize, int knobSpacing);

    /* Updating */
    bool shouldTriggerGlobalUpdate(Slider* slider) override;
    bool updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) override;
    void doGlobalUIUpdate(bool force) override;
    void makeKnobsVisibleAndListen();
    void reduceDetail() override;
    void restoreDetail() override;

    /* Events */
    virtual Array<Rectangle<int> > getOutlinableRects();
    virtual Array<int> getApplicableKnobs();
    void resized() override;

    [[nodiscard]] virtual String getKnobName(int index) const;
    Component* getComponent(int which) override;
    void buttonClicked (Button* button) override;
    virtual void effectEnablementChanged(bool sendUIUpdate, bool sendDspUpdate);
    virtual void setExtraTitleElements(Rectangle<int>& r) {}
    virtual void setExtraRightElements(Rectangle<int>& r) {}
    virtual void setEffectEnabled(bool enabled, bool sendUIUpdate, bool sendDspUpdate);

    [[nodiscard]] virtual bool isEffectEnabled() const { return enabled; }
    [[nodiscard]] const String& getEffectName() const { return name; 		}

private:
    void paintKnobNames(Graphics& g);

protected:
    int fxEnum;
    int updateSource;
    int minTitleSize;
    // Retained for the unextracted UnisonUI path; direct effects override access/commands.
    bool enabled, haveInitialised;

    Ref<Effect> effect;

    Font 		font;
    String 		name;
    InsetLabel 	title;
    IconButton enableButton;
};

class DirectEffectUI :
        public GuilessEffect
    ,   private CycleEffectsDocument::Listener {
public:
    DirectEffectUI(const String& name, const String& displayName, SingletonRepo* repo,
                   Effect& effect, EffectParameterState& parameters, int fxEnum,
                   int source = UpdateSources::SourceNull);

    void init() override;
    bool isEffectEnabled() const override;
    void setEffectEnabled(bool enabled, bool sendUIUpdate, bool sendDspUpdate) override;
    bool updateDsp(int index, double value, bool doFurtherUpdate) override;
    void overrideValueOptionally(int index, double& value) override;
    void finishedUpdatingAllSliders() override;

    void writeXML(XmlElement* element) const override;
    bool readXML(const XmlElement* element) override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;

protected:
    double parameterDefault(int index) const;

private:
    void refreshParameterDisplays();
    void effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) override;
    EffectParameterState& parameterState;
    std::unique_ptr<CycleEffectsDocument::Subscription> documentSubscription;
};
