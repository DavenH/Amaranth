#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>

#include "JuceHeader.h"

#include "Support/CycleTestHarness.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Audio/Voices/SynthesizerVoice.h"
#include "../../UI/Panels/OscControlPanel.h"
#include "../../Util/CycleEnums.h"

using Catch::Approx;
using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;
using juce::File;
using juce::roundToInt;
using juce::Slider;
using juce::String;
using juce::var;

namespace {
    class ControllerObservingSynthVoice : public SynthesizerVoice {
    public:
        using SynthesizerVoice::SynthesizerVoice;

        void controllerMoved(int controllerNumber, int newValue) override {
            ++controllerUpdates;
            lastController = controllerNumber;
            lastValue = newValue;
            lengthAtDispatch = getSingletonRepo()->get<SynthAudioSource>("SynthAudioSource")
                    .getVoiceLengthSeconds();
            SynthesizerVoice::controllerMoved(controllerNumber, newValue);
        }

        int controllerUpdates{};
        int lastController{};
        int lastValue{};
        float lengthAtDispatch{};
    };
}

TEST_CASE("Oscillator engine targets follow commands and presets without retargeting voices for sample length",
          "[cycle][oscillator-targets]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& panel = repo.get<OscControlPanel>("OscControlPanel");
    auto& parameters = panel.getParamGroup();
    const int saturation = repo.get<AppConstants>("AppConstants").getAppConstant(
            Constants::ControllerValueSaturation);

    auto expectTargets = [&](float lengthSeconds, float gain) {
        REQUIRE(source.getVoiceLengthSeconds() == lengthSeconds);
        REQUIRE(source.getOutputGain() == gain);
        REQUIRE(source.getOutputGainForTesting() == gain);
        REQUIRE(panel.getLengthInSeconds() == lengthSeconds);
        REQUIRE(panel.getVolumeScale() == gain);
        source.updateTempoScale();
        // The standalone harness runs at the existing fixed 120 BPM, 4/4 tempo.
        REQUIRE(source.getTempoScale() == Approx(2.0 / lengthSeconds));
    };

    REQUIRE(parameters.getKnobValue(OscControlPanel::Speed) == 0.5);
    REQUIRE(parameters.getKnobValue(OscControlPanel::Volume) == 0.5);
    expectTargets((float) CycleDsp::voiceLengthSeconds(0.5f), CycleDsp::outputGain(0.5f));

    auto* voice = new ControllerObservingSynthVoice(0, &repo);
    source.synth.addVoice(voice);
    int expectedControllerUpdates = 0;

    for (float unitValue : { 0.21f, 0.78f }) {
        const float lengthSeconds = (float) CycleDsp::voiceLengthSeconds(unitValue);
        parameters.setKnobValue(OscControlPanel::Speed, unitValue, false);
        ++expectedControllerUpdates;
        REQUIRE(voice->controllerUpdates == expectedControllerUpdates);
        REQUIRE(voice->lastController == Synthesizer::SpeedParam);
        REQUIRE(voice->lengthAtDispatch == lengthSeconds);
        REQUIRE(voice->lastValue == roundToInt(saturation * lengthSeconds));

        parameters.setKnobValue(OscControlPanel::Volume, 1.f - unitValue, false);
        REQUIRE(voice->controllerUpdates == expectedControllerUpdates);
        expectTargets(lengthSeconds, CycleDsp::outputGain(1.f - unitValue));
    }

    const float lastLength = source.getVoiceLengthSeconds();
    const float lastGain = source.getOutputGain();
    parameters.setKnobValue(OscControlPanel::Octave, 0.75, false);
    ++expectedControllerUpdates;
    REQUIRE(voice->controllerUpdates == expectedControllerUpdates);
    REQUIRE(voice->lastController == Synthesizer::OctaveParam);
    REQUIRE(voice->lastValue == roundToInt(saturation * OscControlPanel::scaleOctave(0.75f)));
    expectTargets(lastLength, lastGain);

    const File presetFile(String(CYCLE_SOURCE_DIR) + "/content/presets/CalmingKeys.cyc");
    REQUIRE(presetFile.existsAsFile());
    const var decoded = Document::readPresetJSON(presetFile.getFullPathName(), 0xc0dedbad);
    const var preset = PresetJson::property(decoded, "preset");
    const var controls = PresetJson::property(preset, "oscControls");
    const var knobs = PresetJson::property(controls, "knobs");
    REQUIRE(knobs.getArray() != nullptr);
    REQUIRE(knobs.getArray()->size() == OscControlPanel::numSliders);
    const float presetLength = (float) CycleDsp::voiceLengthSeconds(
            (float) double(knobs[OscControlPanel::Speed]));
    const float presetGain = CycleDsp::outputGain((float) double(knobs[OscControlPanel::Volume]));
    REQUIRE(presetLength != lastLength);
    REQUIRE(presetGain != lastGain);

    {
        ScopedPresetLoadSuppression suppressPresetUpdates(repo);
        REQUIRE(repo.get<Document>("Document").open(presetFile.getFullPathName()));
    }
    expectTargets(presetLength, presetGain);
    REQUIRE(voice->lengthAtDispatch == presetLength);
    REQUIRE(voice->lastController == Synthesizer::SpeedParam);
    REQUIRE(voice->lastValue == roundToInt(saturation * presetLength));

    // Engine commands must be observable even while the legacy sliders are unchanged.
    const float commandedGain = CycleDsp::outputGain(0.18f);
    source.paramChanged(Synthesizer::VolumeParam, commandedGain);
    source.paramChanged(Synthesizer::SpeedParam, 7.125f);
    REQUIRE(voice->lengthAtDispatch == 7.125f);
    expectTargets(7.125f, commandedGain);

    const int controllerUpdatesBeforeSampleLength = voice->controllerUpdates;
    auto* speedSlider = parameters.getKnob<Slider>(OscControlPanel::Speed);
    REQUIRE(speedSlider != nullptr);
    for (float requestedSeconds : { 1.234f, 0.001f, 1000.f }) {
        panel.setLengthInSeconds(requestedSeconds);
        const float expectedUnitValue = CycleDsp::voiceLengthUnitValue(requestedSeconds);
        REQUIRE(speedSlider->getValue() == Approx(expectedUnitValue));
        REQUIRE(parameters.getKnobValue(OscControlPanel::Speed) == expectedUnitValue);
        expectTargets((float) CycleDsp::voiceLengthSeconds(expectedUnitValue), commandedGain);
        REQUIRE(voice->controllerUpdates == controllerUpdatesBeforeSampleLength);
        REQUIRE(voice->lastController == Synthesizer::SpeedParam);
        REQUIRE(voice->lastValue == roundToInt(saturation * 7.125f));
        REQUIRE(voice->lengthAtDispatch == 7.125f);
    }
}

TEST_CASE("Programmatic oscillator length supersedes pending automation without dispatching controllers",
          "[cycle][oscillator-targets][automation]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppressPresetUpdates(repo);
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& panel = repo.get<OscControlPanel>("OscControlPanel");
    auto& parameters = panel.getParamGroup();
    auto* speedSlider = parameters.getKnob<Slider>(OscControlPanel::Speed);
    auto* volumeSlider = parameters.getKnob<Slider>(OscControlPanel::Volume);
    REQUIRE(speedSlider != nullptr);
    REQUIRE(volumeSlider != nullptr);

    auto* voice = new ControllerObservingSynthVoice(0, &repo);
    source.synth.addVoice(voice);
    constexpr float automatedSpeed = 0.81f;
    constexpr float automatedVolume = 0.23f;
    const float automatedLength = (float) CycleDsp::voiceLengthSeconds(automatedSpeed);
    const float automatedGain = CycleDsp::outputGain(automatedVolume);
    parameters.setKnobValue(OscControlPanel::Speed, automatedSpeed, false, true);
    parameters.setKnobValue(OscControlPanel::Volume, automatedVolume, false, true);

    REQUIRE(speedSlider->getValue() == 0.5);
    REQUIRE(volumeSlider->getValue() == 0.5);
    REQUIRE(parameters.getKnobValue(OscControlPanel::Speed) == automatedSpeed);
    REQUIRE(parameters.getKnobValue(OscControlPanel::Volume) == automatedVolume);
    REQUIRE(source.getVoiceLengthSeconds() == automatedLength);
    REQUIRE(panel.getLengthInSeconds() == automatedLength);
    REQUIRE(source.getOutputGain() == automatedGain);
    REQUIRE(panel.getVolumeScale() == automatedGain);
    REQUIRE(voice->controllerUpdates == 1);
    REQUIRE(voice->lastController == Synthesizer::SpeedParam);
    REQUIRE(voice->lengthAtDispatch == automatedLength);
    const int automatedControllerValue = voice->lastValue;

    constexpr float requestedSeconds = 1.234f;
    const float sampleLengthUnitValue = CycleDsp::voiceLengthUnitValue(requestedSeconds);
    const float sampleLengthSeconds = (float) CycleDsp::voiceLengthSeconds(sampleLengthUnitValue);
    panel.setLengthInSeconds(requestedSeconds);

    auto expectSampleLengthPublication = [&] {
        const var knobs = PresetJson::property(panel.writeJSON(), "knobs");
        REQUIRE(knobs.getArray() != nullptr);
        REQUIRE(knobs.getArray()->size() == OscControlPanel::numSliders);
        REQUIRE(double(knobs[OscControlPanel::Speed]) == sampleLengthUnitValue);
        REQUIRE(double(knobs[OscControlPanel::Volume]) == automatedVolume);
        REQUIRE(speedSlider->getValue() == sampleLengthUnitValue);
        REQUIRE(parameters.getKnobValue(OscControlPanel::Speed) == sampleLengthUnitValue);
        REQUIRE(source.getVoiceLengthSeconds() == sampleLengthSeconds);
        REQUIRE(panel.getLengthInSeconds() == sampleLengthSeconds);
        REQUIRE(parameters.getKnobValue(OscControlPanel::Volume) == automatedVolume);
        REQUIRE(source.getOutputGain() == automatedGain);
        REQUIRE(voice->controllerUpdates == 1);
        REQUIRE(voice->lastController == Synthesizer::SpeedParam);
        REQUIRE(voice->lastValue == automatedControllerValue);
        REQUIRE(voice->lengthAtDispatch == automatedLength);
    };

    expectSampleLengthPublication();
    REQUIRE(volumeSlider->getValue() == 0.5);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    expectSampleLengthPublication();
    // This unrelated pending update proves that the queued display flush ran.
    REQUIRE(volumeSlider->getValue() == automatedVolume);
    const var flushedKnobs = PresetJson::property(panel.writeJSON(), "knobs");
    REQUIRE(double(flushedKnobs[OscControlPanel::Volume]) == automatedVolume);
}

TEST_CASE("Oscillator queued persistence and sparse restore use the latest accepted model value",
          "[cycle][oscillator-targets][queued-persistence-characterization]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppressPresetUpdates(repo);
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& panel = repo.get<OscControlPanel>("OscControlPanel");
    auto& parameters = panel.getParamGroup();
    auto* volume = parameters.getKnob<Slider>(OscControlPanel::Volume);
    REQUIRE(volume != nullptr);

    // Saving and missing-value fallback must not depend on an asynchronous widget flush.
    constexpr double command = 0.23;
    parameters.setKnobValue(OscControlPanel::Volume, command, false, true);
    REQUIRE(parameters.getKnobValue(OscControlPanel::Volume) == command);
    REQUIRE(source.getOutputGain() == CycleDsp::outputGain(float(command)));
    REQUIRE(volume->getValue() == 0.5);
    const var pendingKnobs = PresetJson::property(panel.writeJSON(), "knobs");
    REQUIRE(double(pendingKnobs[OscControlPanel::Volume]) == command);

    juce::XmlElement saved("Preset");
    panel.writeXML(&saved);
    const auto* controls = saved.getChildByName("OscControls");
    REQUIRE(controls != nullptr);
    const auto* knobs = controls->getChildByName("Knobs");
    REQUIRE(knobs != nullptr);
    const auto* first = knobs->getFirstChildElement();
    REQUIRE(first != nullptr);
    REQUIRE(first->getDoubleAttribute("value") == command);

    auto sparse = PresetJson::object();
    sparse->setProperty("knobs", var(juce::Array<var> { PresetJson::toVar(PresetJson::object()) }));
    REQUIRE(panel.readJSON(PresetJson::toVar(sparse)));
    REQUIRE(parameters.getKnobValue(OscControlPanel::Volume) == command);
    REQUIRE(source.getOutputGain() == CycleDsp::outputGain(float(command)));
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(volume->getValue() == command);
}
