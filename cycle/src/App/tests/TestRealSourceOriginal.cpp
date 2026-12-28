#include <cstdlib>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Settings.h>

#include "Support/CycleTestHarness.h"
#include "Support/RealSourceTrace.h"
#include "../Initializer.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Panels/OscControlPanel.h"

namespace {
    juce::var captureCase(const char* presetName, const char* profile, double sampleRate) {
        CycleTestSupport::CycleTestHarness harness;
        auto& repo = harness.getRepo();
        CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
        auto& document = repo.get<Document>("Document");
        document.registerSavable(&repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
        const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + presetName);
        REQUIRE(document.open(file.getFullPathName()));
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        if (juce::String(profile) == "unison") {
            auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
            for (int group : { LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                for (int index = 0; index < layers.layerCount(group); ++index) {
                    layers.setActive(group, index, false);
                }
            }
            source.getUnison().setEnabled(true);
            source.getUnison().setParameter(Unison::Order, 0.25, 0);
            source.getUnison().audioThreadUpdate();
        }
        auto input = PresetJson::object();
        input->setProperty("preset", presetName);
        input->setProperty("profile", profile);
        input->setProperty("sampleRate", sampleRate);
        input->setProperty("seedSalt", repo.get<Initializer>("Initializer").getInstanceId());
        input->setProperty("initialModWheel", RealSourceTestSupport::initialModWheel);
        input->setProperty("configuration", RealSourceTestSupport::captureConfiguration(repo));
        input->setProperty("root", document.exportPresetJSON());
        input->setProperty("gain", double(source.getOutputGain()));
        input->setProperty("length", double(source.getVoiceLengthSeconds()));
        const auto& controls = repo.get<OscControlPanel>("OscControlPanel");
        const auto knobs = PresetJson::property(controls.writeJSON(), "knobs");
        input->setProperty("octave", double(OscControlPanel::scaleOctave(
                static_cast<float>(double(knobs[OscControlPanel::Octave])))));
        RealSourceTestSupport::prepareSource(repo, sampleRate, RealSourceTestSupport::initialModWheel);
        auto result = PresetJson::object();
        result->setProperty("input", PresetJson::toVar(input));
        const auto trace = RealSourceTestSupport::renderTrace(repo);
        result->setProperty("trace", trace);
        juce::Logger::writeToLog(juce::String("Real source original: ") + presetName
                + " rate=" + juce::String(sampleRate)
                + " magnitude=" + juce::String(PresetJson::boolProperty(trace, "magnitude") ? 1 : 0)
                + " unison=" + juce::JSON::toString(PresetJson::property(trace, "checkpoints")[0])
                + " energy=" + juce::String(PresetJson::doubleProperty(trace, "energy"), 9)
                + " tail=" + juce::String(PresetJson::doubleProperty(trace, "tailEnergy"), 9));
        return PresetJson::toVar(result);
    }
}

TEST_CASE("Original full source captures genuine preset voices, live controls and output-rate tails",
          "[cycle][real-source-original][parity]") {
    if (std::getenv("AMARANTH_REAL_SOURCE_WRITE_ORACLE") == nullptr
            && std::getenv("AMARANTH_REAL_SOURCE_ORACLE") == nullptr) {
        SKIP("Explicit pre-cut capture or comparison requested through AMARANTH_REAL_SOURCE_* only");
    }
    auto result = PresetJson::object();
    const char* selection = std::getenv("AMARANTH_REAL_SOURCE_PRESETS");
    const auto presets = juce::StringArray::fromTokens(
            selection != nullptr ? selection : "Epiano2.cyc", ",", "");
    for (const auto& preset : presets) {
        for (const char* profile : { "filter", "unison" }) {
            for (double rate : { 44100.0, 48000.0 }) {
                const juce::String key = preset + "/" + profile + "/" + juce::String(static_cast<int>(rate));
                const char* selectedCase = std::getenv("AMARANTH_REAL_SOURCE_CASE");
                if (selectedCase != nullptr && key != selectedCase) {
                    continue;
                }
                INFO("original source case=" << key.toStdString());
                result->setProperty(key, captureCase(preset.toRawUTF8(), profile, rate));
            }
        }
    }
    if (std::getenv("AMARANTH_REAL_SOURCE_ORACLE") != nullptr) {
        const auto expected = RealSourceTestSupport::readOracle();
        const auto& cases = result->getProperties();
        for (int index = 0; index < cases.size(); ++index) {
            const auto key = cases.getName(index);
            INFO("original repeat=" << key.toString().toStdString());
            const auto actualCase = cases.getValueAt(index);
            const auto expectedCase = PresetJson::property(expected, key);
            RealSourceTestSupport::compareTrace(PresetJson::property(actualCase, "input"),
                                                PresetJson::property(expectedCase, "input"));
            RealSourceTestSupport::compareTrace(PresetJson::property(actualCase, "trace"),
                                                PresetJson::property(expectedCase, "trace"));
        }
    }
    if (const char* path = std::getenv("AMARANTH_REAL_SOURCE_WRITE_ORACLE")) {
        const juce::File file(juce::String::fromUTF8(path));
        REQUIRE_FALSE(file.existsAsFile());
        REQUIRE(file.replaceWithText(juce::JSON::toString(PresetJson::toVar(result))));
    }
}
