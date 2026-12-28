#pragma once

#include <App/SingletonAccessor.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Obj/Ref.h>
#include <UI/ParameterGroup.h>

#include "JuceHeader.h"
#include "../../App/CycleOscillatorDocument.h"
#include "../TourGuide.h"
#include "../Widgets/HSlider.h"

class SynthAudioSource;

class OscControlPanel :
        public juce::Component
    ,   public ParameterGroup::Worker
    ,   private CycleOscillatorDocument::Listener
    ,   public Timer
    ,   public TourGuide
    ,   public SingletonAccessor {
public:
    enum HSliders {
        Volume = CycleOscillatorDocument::Volume,
        Octave = CycleOscillatorDocument::Octave,
        Speed = CycleOscillatorDocument::Speed,
        numSliders = CycleOscillatorDocument::numParameters
    };

    explicit OscControlPanel(SingletonRepo* repo);
    ~OscControlPanel() override;

    /* UI */
    void paint(Graphics& g) override;
    void resized() override;
    void init() override;

    /* Persistence */
    void writeXML(XmlElement* element) const;
    bool readXML(const XmlElement* element);
    var writeJSON() const;
    bool readJSON(const var& object);

    /* Events */
    bool updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) override;
    bool shouldTriggerGlobalUpdate(Slider* slider) override;
    void restoreDetail() override;
    void reduceDetail() override;
    void doGlobalUIUpdate(bool force) override;
    void sliderValueChanged(Slider* slider);
    void setLengthInSeconds(float value);
    void timerCallback() override;
    Component* getComponent(int) override;

    float getVolumeScale();
    [[nodiscard]] float getLengthInSeconds() const;

    static float scaleVolume(float val) { return CycleDsp::outputGain(val); }
    static float scaleOctave(float val) { return CycleOscillatorDocument::scaleOctave(val); }
    static float scaleSpeed(float val) {
        return (float) CycleDsp::voiceLengthSeconds(val);
    }
    static float scaleSpeedInv(float val) {
        return CycleDsp::voiceLengthUnitValue(val);
    }
    static float scalePhase(float val) { return val; }

private:
    bool doUpdateWithSpeedSlider();
    void oscillatorChanged(unsigned touched, CycleOscillatorDocument::DisplayDelivery delivery) override;

    juce::WeakReference<CycleOscillatorDocument> oscillatorDocument;
    std::unique_ptr<CycleOscillatorDocument::Subscription> subscription;

    float currentVolumeLevel {};

    Ref<SynthAudioSource> synth;
    Ref<HSlider> volume;
    Ref<HSlider> octave;
    Ref<HSlider> speed;
    Ref<HSlider> phase;

    HSlider* hSliders[numSliders] {};
};
