#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <limits>
#include <memory>
#include <thread>
#include <type_traits>
#include <vector>

#include <App/AppConstants.h>
#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>

#include "../../Audio/Effects/Delay.h"
#include "../../Audio/Effects/Equalizer.h"
#include "../../Audio/Effects/Reverb.h"

namespace {
    using juce::Array;
    using juce::var;
    constexpr int blockSize = 512;

    class HeadlessRepo : public SingletonRepo {
    public:
        HeadlessRepo() {
            dummyStream = std::make_unique<juce::MemoryOutputStream>();
        }
    };

    struct HeadlessEffects {
        HeadlessEffects() : constants(&repo), delay(&repo), reverb(&repo), equalizer(&repo) {
            constants.setConstant(Constants::FreqTensionScale, 50);
            repo.addExternal(&constants);
            equalizer.init();
        }

        // Reverb's existing MultiTimer needs events, not any Cycle Component or Initializer.
        juce::ScopedJuceInitialiser_GUI events;
        HeadlessRepo repo;
        AppConstants constants;
        CycDelay delay;
        ReverbEffect reverb;
        Equalizer equalizer;
    };

    class BlockedSaveSnapshot : public EffectParameterState::Snapshot {
    public:
        explicit BlockedSaveSnapshot(const Snapshot& values) : Snapshot(values) {
        }

        double parameterValue(int index) const override {
            if (index == 1) {
                codecEntered.signal();
                codecRelease.wait();
            }
            return Snapshot::parameterValue(index);
        }

        bool waitForCodec() const {
            return codecEntered.wait(5000);
        }

        void releaseCodec() const {
            codecRelease.signal();
        }

    private:
        mutable juce::WaitableEvent codecEntered;
        mutable juce::WaitableEvent codecRelease { true };
    };

    var stateWith(bool enabled, Array<var> values) {
        auto state = PresetJson::object();
        state->setProperty("enabled", enabled);
        state->setProperty("knobs", var(values));
        return PresetJson::toVar(state);
    }

    std::vector<float> render(Effect& effect, int blocks = 16) {
        juce::AudioSampleBuffer audio(2, blockSize);
        std::vector<float> result;
        result.reserve(static_cast<size_t>(2 * blockSize * blocks));
        for (int block = 0; block < blocks; ++block) {
            audio.clear();
            if (block == 0) {
                audio.setSample(0, 0, 1.f);
                audio.setSample(1, 0, 0.5f);
            }
            effect.process(audio);
            for (int channel = 0; channel < 2; ++channel) {
                const Buffer<float> output(audio, channel);
                result.insert(result.end(), output.get(), output.get() + output.size());
            }
        }
        return result;
    }

    void settle(CycDelay& effect) {
        effect.audioThreadUpdate();
    }

    void settle(ReverbEffect& effect) {
        effect.setPendingAction(ReverbEffect::blockSize, blockSize);
        effect.updateParametersToTarget();
    }

    void settle(Equalizer& effect) {
        effect.clearGraphicBuffer();
        effect.updateParametersToTarget();
    }

    template<class Dsp>
    void requireHeadlessSequence(Dsp& effect, int parameter, double first, double second) {
        auto& state = effect.parameters();
        const auto disabled = render(effect);
        REQUIRE_FALSE(effect.isEnabled());
        REQUIRE(state.readJSON(state.writeJSON(), 2.0));
        REQUIRE(state.setEnabled(true));
        const auto revision = state.revision();

        const auto firstChange = state.setParameter(parameter, first);
        REQUIRE(firstChange.accepted);
        REQUIRE(firstChange.targetChanged);
        REQUIRE(state.commandValue(parameter) == first);
        settle(effect);
        const auto firstAudio = render(effect);
        REQUIRE(firstAudio != disabled);

        const auto secondChange = state.setParameter(parameter, second);
        REQUIRE(secondChange.accepted);
        REQUIRE(secondChange.targetChanged);
        REQUIRE(state.revision() == revision + 2);
        settle(effect);
        const auto secondAudio = render(effect);
        REQUIRE(secondAudio != firstAudio);

        const var saved = state.writeJSON();
        const var knobs = PresetJson::property(saved, "knobs");
        REQUIRE(double(knobs.getArray()->getReference(parameter)) == second);
        REQUIRE(state.setEnabled(false));
        REQUIRE(render(effect) == disabled);
        REQUIRE(state.readJSON(saved, 2.0));
        settle(effect);
        REQUIRE(render(effect) != disabled);
        const bool sameState = juce::JSON::toString(state.writeJSON()) == juce::JSON::toString(saved);
        REQUIRE(sameState);
    }

    template<class Dsp>
    void requireOraclePhases(const var& oracle, const juce::String& name) {
        const auto& phases = oracle.getDynamicObject()->getProperties();
        int compared = 0;
        for (int index = 0; index < phases.size(); ++index) {
            const auto phaseName = phases.getName(index).toString();
            if (!phaseName.startsWith(name + "/") && !phaseName.endsWith("/" + name)) {
                continue;
            }
            const var phase = phases.getValueAt(index);
            const var expectedSamples = PresetJson::property(phase, "samples");
            if (!expectedSamples.isArray()) {
                continue;
            }
            INFO("headless oracle phase=" << phaseName.toStdString());
            HeadlessEffects fixture;
            Dsp& effect = [&]() -> Dsp& {
                if constexpr (std::is_same_v<Dsp, CycDelay>) {
                    return fixture.delay;
                } else if constexpr (std::is_same_v<Dsp, ReverbEffect>) {
                    return fixture.reverb;
                } else {
                    return fixture.equalizer;
                }
            }();

            const var expectedState = PresetJson::property(phase, "state");
            if (phaseName.endsWith("/constructor-enabled")) {
                effect.parameters().setEnabled(true);
            } else if (!phaseName.endsWith("/initial-disabled")) {
                REQUIRE(effect.parameters().readJSON(expectedState, 2.0));
            }
            const bool sameState = juce::JSON::toString(effect.parameters().writeJSON())
                    == juce::JSON::toString(expectedState);
            REQUIRE(sameState);
            settle(effect);
            const int blocks = expectedSamples.getArray()->size() / (2 * blockSize);
            const auto actual = render(effect, blocks);
            REQUIRE(actual.size() == static_cast<size_t>(expectedSamples.getArray()->size()));
            for (size_t sample = 0; sample < actual.size(); ++sample) {
                REQUIRE(actual[sample] == float(double(expectedSamples.getArray()->getReference(static_cast<int>(sample)))));
            }
            ++compared;
        }
        REQUIRE(compared >= 8);
    }
}

TEST_CASE("Direct effects own enablement and successive audible targets without Cycle Components",
          "[cycle][direct-effect-state][headless][audio]") {
    HeadlessEffects effects;
    requireHeadlessSequence(effects.delay, CycDelay::Time, 0.15, 0.25);
    requireHeadlessSequence(effects.reverb, ReverbEffect::Wet, 0.15, 0.75);
    requireHeadlessSequence(effects.equalizer, Equalizer::Band3Gain, 0.25, 0.75);
}

TEST_CASE("Direct effect commands retain DSP return semantics and reject invalid targets",
          "[cycle][direct-effect-state][headless][commands]") {
    HeadlessEffects effects;
    auto& delay = effects.delay.parameters();
    const auto revision = delay.revision();
    const auto first = delay.setParameter(CycDelay::Time, 0.15, false);
    const auto second = delay.setParameter(CycDelay::Time, 0.25, false);
    REQUIRE(first.targetChanged);
    REQUIRE(second.targetChanged);
    REQUIRE_FALSE(first.dspSignificant);
    REQUIRE_FALSE(second.dspSignificant);
    REQUIRE(delay.revision() == revision + 2);

    const auto beforeInvalid = delay.revision();
    for (double value : { std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::quiet_NaN() }) {
        REQUIRE_FALSE(delay.setParameter(CycDelay::Time, value).accepted);
    }
    REQUIRE_FALSE(delay.setParameter(-1, 0.5).accepted);
    REQUIRE_FALSE(delay.setParameter(CycDelay::numDelayParams, 0.5).accepted);
    REQUIRE(delay.revision() == beforeInvalid);
    REQUIRE(delay.commandValue(CycDelay::Time) == 0.25);

    REQUIRE(delay.setParameter(CycDelay::Wet, 1.5).accepted);
    REQUIRE(delay.commandValue(CycDelay::Wet) == 1.5);
    REQUIRE(delay.parameterValue(CycDelay::Wet) == 1.0);
    const var knobs = PresetJson::property(delay.writeJSON(), "knobs");
    REQUIRE(double(knobs.getArray()->getReference(CycDelay::Wet)) == 1.0);
}

TEST_CASE("Direct effect restoration preserves partial JSON and ordered sparse XML contracts",
          "[cycle][direct-effect-state][headless][codec]") {
    HeadlessEffects effects;
    auto& delay = effects.delay.parameters();
    const var defaults = delay.writeJSON();
    REQUIRE(delay.readJSON(stateWith(true, { 0.15 }), 2.0));
    REQUIRE(delay.commandValue(CycDelay::Time) == 0.15);
    REQUIRE(delay.commandValue(CycDelay::SpinIters) == double(0.2f));
    REQUIRE(delay.isEnabled());
    REQUIRE_FALSE(delay.readJSON(var(), 2.0));
    REQUIRE(delay.commandValue(CycDelay::Time) == 0.15);

    juce::XmlElement xml("Effects");
    auto* effect = xml.createNewChildElement("DelayUI");
    auto* knobs = effect->createNewChildElement("Knobs");
    for (double value : { 0.3, 0.4 }) {
        auto* knob = knobs->createNewChildElement("Knob");
        knob->setAttribute("number", CycDelay::Time);
        knob->setAttribute("value", value);
    }
    auto* retained = knobs->createNewChildElement("Knob");
    retained->setAttribute("number", CycDelay::Feedback);
    auto* invalid = knobs->createNewChildElement("Knob");
    invalid->setAttribute("number", -1);
    invalid->setAttribute("value", 0.9);
    effect->setAttribute("enabled", true);
    REQUIRE(delay.readXML(&xml, 2.0));
    REQUIRE(delay.commandValue(CycDelay::Time) == 0.4);
    REQUIRE(delay.commandValue(CycDelay::Feedback) == 0.5);

    juce::XmlElement missing("Effects");
    REQUIRE(delay.readXML(&missing, 2.0));
    REQUIRE(delay.isEnabled());
    REQUIRE(delay.commandValue(CycDelay::SpinIters) == 0.5);
    REQUIRE(delay.readJSON(defaults, 2.0));
    REQUIRE_FALSE(delay.isEnabled());
    REQUIRE(delay.commandValue(CycDelay::SpinIters) == double(0.2f));
}

TEST_CASE("Unchanged final Delay commands still flush the legacy deferred batch",
          "[cycle][direct-effect-state][headless][preparation]") {
    HeadlessEffects effects;
    auto& state = effects.delay.parameters();
    REQUIRE(state.readJSON(stateWith(true, { 0.15 }), 2.0));
    const auto deferred = render(effects.delay);
    const auto revision = state.revision();
    const auto flush = state.setParameter(CycDelay::Wet, state.commandValue(CycDelay::Wet));
    REQUIRE(flush.accepted);
    REQUIRE_FALSE(flush.targetChanged);
    REQUIRE(state.revision() == revision);
    REQUIRE(render(effects.delay) != deferred);
}

TEST_CASE("Reverb product version migration and EQ restore settling belong to the headless owner",
          "[cycle][direct-effect-state][headless][migration]") {
    HeadlessEffects effects;
    auto& reverb = effects.reverb.parameters();
    const var saved = stateWith(true, { 0.2, 0.3, 1.0, 0.8, 0.4 });
    REQUIRE(reverb.readJSON(saved, 1.4));
    REQUIRE(reverb.commandValue(ReverbEffect::Highpass) == 0.05);
    REQUIRE(reverb.readJSON(saved, 2.0));
    REQUIRE(reverb.commandValue(ReverbEffect::Highpass) == 0.8);
    REQUIRE(reverb.readJSON(saved, 1.4));
    REQUIRE(reverb.commandValue(ReverbEffect::Highpass) == 0.05);

    auto& equalizer = effects.equalizer;
    REQUIRE(equalizer.parameters().readJSON(stateWith(true, { 0.75 }), 2.0));
    REQUIRE(equalizer.getGain(0) == equalizer.getGainTarget(0));
    REQUIRE(equalizer.getGain(0) == Equalizer::calcGain(0.75));
    REQUIRE(equalizer.parameters().setParameter(Equalizer::Band1Gain, 0.25).accepted);
    REQUIRE(equalizer.getGain(0) != equalizer.getGainTarget(0));
    REQUIRE(equalizer.parameters().readJSON(stateWith(true, {}), 2.0));
    REQUIRE(equalizer.getGain(0) == equalizer.getGainTarget(0));
}

TEST_CASE("Blocked direct effect snapshot codecs do not retain the authoritative command gate",
          "[cycle][direct-effect-state][headless][codec][concurrency]") {
    bool saveXML = false;
    SECTION("JSON allocation and value encoding use the detached snapshot") {
    }
    SECTION("XML allocation and value encoding use the detached snapshot") {
        saveXML = true;
    }

    HeadlessEffects effects;
    auto& state = effects.equalizer.parameters();
    REQUIRE(state.setEnabled(true));
    REQUIRE(state.setParameter(Equalizer::Band3Gain, 0.25).accepted);
    const auto beforeRevision = state.revision();
    const var beforeJSON = state.writeJSON();
    juce::XmlElement beforeXML("Effects");
    state.writeXML(&beforeXML);
    BlockedSaveSnapshot snapshot(state.snapshot());
    REQUIRE(snapshot.parameterCount() == Equalizer::numParams);

    var savedJSON;
    juce::XmlElement savedXML("EqualizerUI");
    std::thread serializer([&] {
        if (saveXML) {
            snapshot.writeXML(savedXML);
        } else {
            savedJSON = snapshot.writeJSON();
        }
    });
    const bool codecBlocked = snapshot.waitForCodec();

    EffectParameterState::Change first;
    EffectParameterState::Change second;
    bool disabled = false;
    juce::WaitableEvent commandsFinished;
    std::thread commands([&] {
        first = state.setParameter(Equalizer::Band3Gain, 0.35);
        second = state.setParameter(Equalizer::Band3Gain, 0.75);
        disabled = state.setEnabled(false);
        commandsFinished.signal();
    });
    const bool commandsWhileCodecBlocked = commandsFinished.wait(5000);

    // Always unblock and join before assertions so a regression cannot strand a worker.
    snapshot.releaseCodec();
    commands.join();
    serializer.join();

    REQUIRE(codecBlocked);
    REQUIRE(commandsWhileCodecBlocked);
    REQUIRE(first.accepted);
    REQUIRE(first.targetChanged);
    REQUIRE(second.accepted);
    REQUIRE(second.targetChanged);
    REQUIRE(disabled);
    REQUIRE(snapshot.isEnabled());
    REQUIRE(snapshot.revision() == beforeRevision);
    REQUIRE(state.revision() == beforeRevision + 3);
    REQUIRE(state.commandValue(Equalizer::Band3Gain) == 0.75);
    REQUIRE(effects.equalizer.getGainTarget(Equalizer::Band3Gain) == Equalizer::calcGain(0.75));

    if (saveXML) {
        REQUIRE(savedXML.toString() == beforeXML.getChildByName("EqualizerUI")->toString());
    } else {
        const bool savedBeforeCommands = juce::JSON::toString(savedJSON) == juce::JSON::toString(beforeJSON);
        REQUIRE(savedBeforeCommands);
    }

    const var nextJSON = state.writeJSON();
    REQUIRE_FALSE(PresetJson::boolProperty(nextJSON, "enabled", true));
    const var nextValues = PresetJson::property(nextJSON, "knobs");
    REQUIRE(double(nextValues.getArray()->getReference(Equalizer::Band3Gain)) == 0.75);
    juce::XmlElement nextXML("Effects");
    state.writeXML(&nextXML);
    const auto* nextEffect = nextXML.getChildByName("EqualizerUI");
    REQUIRE_FALSE(nextEffect->getBoolAttribute("enabled", true));
    const auto* nextKnob = nextEffect->getChildByName("Knobs")->getChildElement(Equalizer::Band3Gain);
    REQUIRE(nextKnob->getDoubleAttribute("value") == 0.75);
}

TEST_CASE("Panel-free direct processors reproduce the independent pre-extraction sample oracle",
          "[cycle][direct-effect-state][headless][parity]") {
    const char* path = std::getenv("AMARANTH_DIRECT_EFFECT_REFERENCE");
    if (path == nullptr) {
        SKIP("Set AMARANTH_DIRECT_EFFECT_REFERENCE to the frozen pre-extraction proof");
    }
    const var oracle = juce::JSON::parse(juce::File(juce::String::fromUTF8(path)));
    REQUIRE(oracle.getDynamicObject() != nullptr);
    requireOraclePhases<CycDelay>(oracle, "Delay");
    requireOraclePhases<ReverbEffect>(oracle, "Reverb");
    requireOraclePhases<Equalizer>(oracle, "EQ");
}
