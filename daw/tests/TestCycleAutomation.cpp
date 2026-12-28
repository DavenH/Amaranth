#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <map>

using namespace juce;

TEST_CASE("Cycle VST3 controls support grouped, ID-based block automation without an editor",
        "[daw][.plugin-host]") {
    ScopedJuceInitialiser_GUI gui;
    const auto file = File::getCurrentWorkingDirectory().getChildFile(
            SystemStats::getEnvironmentVariable("DAW_PLUGIN", "build/plugin-debug/cycle/Cycle.vst3"));
    const bool v2 = file.getFileName() == "CycleV2.vst3";
    if (!v2 && file.getFileName() != "Cycle.vst3") {
        SKIP("This parameter contract applies to the Cycle instruments");
    }
    AudioPluginFormatManager formats;
    formats.addDefaultFormats();
    OwnedArray<PluginDescription> types;
    for (auto* format : formats.getFormats()) {
        if (format->getName() == "VST3") {
            format->findAllTypesForFile(types, file.getFullPathName());
        }
    }
    REQUIRE(types.size() == 1);
    String error;
    auto instance = formats.createPluginInstance(*types[0], 48000., 512, error);
    INFO(error.toStdString());
    REQUIRE(instance);
    instance->prepareToPlay(48000., 512);
    std::map<String, HostedAudioProcessorParameter*> controls;
    for (auto* parameter : instance->getParameters()) {
        auto* hosted = dynamic_cast<HostedAudioProcessorParameter*>(parameter);
        REQUIRE(hosted);
        REQUIRE(controls.emplace(hosted->getParameterID(), hosted).second);
    }
    REQUIRE(controls.size() == 2112);
    REQUIRE(controls.at("1652125811")->getName(64) == "Bypass");
    if (!v2) {
        REQUIRE(controls.at("1886548852")->getName(64) == "Program");
    }
    REQUIRE(controls.at("945785985")->getName(64) == "Modulation Utility 01");
    REQUIRE(controls.at("945786046")->getName(64) == "Modulation Utility 20");
    auto* detune = controls.at("1027120325");
    REQUIRE(detune->getName(64) == "Unison Detune");
    REQUIRE(detune->getLabel() == "cents");
    REQUIRE(detune->getValueForText("35 cents") == 0.5f);
    REQUIRE(detune->getText(0.5f, 32).getFloatValue() == 35.f);
    auto* wet = controls.at("1677259899");
    StringArray path;
    for (auto* group : instance->getParameterTree().getGroupsForParameter(wet)) {
        path.add(group->getName());
    }
    REQUIRE(path.joinIntoString("/") == "Effects/Delay");
    REQUIRE(wet->getLabel() == "%");

    auto* target = controls.at(v2 ? "950082647" : "1746902400");
    REQUIRE(target->isAutomatable());
    AudioBuffer<float> buffer(2, 512);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, 60, (uint8) 110), 0);
    target->beginChangeGesture();
    float peaks[3] {};
    const float values[] { 0.25f, 0.f, 1.f };
    for (int stage = 0; stage < 3; ++stage) {
        target->setValueNotifyingHost(values[stage]);
        for (int block = 0; block < 16; ++block) {
            buffer.clear();
            instance->processBlock(buffer, midi);
            midi.clear();
            const float peak = buffer.getMagnitude(0, 512);
            REQUIRE(std::isfinite(peak));
            if (block > 0) {
                peaks[stage] = jmax(peaks[stage], peak);
            }
        }
        REQUIRE(target->getValue() == values[stage]);
    }
    target->endChangeGesture();
    instance->releaseResources();
    REQUIRE(peaks[0] > 0.f);
    REQUIRE(peaks[2] > 0.f);
    if (v2) {
        REQUIRE(peaks[1] == 0.f);
    }
}
