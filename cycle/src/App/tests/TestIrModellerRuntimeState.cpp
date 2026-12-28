#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <limits>
#include <thread>

#include "Support/IrModellerTestSupport.h"

namespace {
    using IrModellerTestSupport::HeadlessIrModeller;

    class BlockedSnapshot : public IrModellerState::Snapshot {
    public:
        explicit BlockedSnapshot(const Snapshot& snapshot) : Snapshot(snapshot) {
        }

        double parameterValue(int index) const override {
            if (index == IrModeller::Postamp) {
                entered.signal();
                release.wait();
            }
            return Snapshot::parameterValue(index);
        }

        mutable juce::WaitableEvent entered;
        mutable juce::WaitableEvent release;
    };

    class BlockedPreparation : public IrModellerState::Sink {
    public:
        bool applyParameter(int index, double value, bool doFurtherUpdate) override {
            entered.signal();
            release.wait();
            return true;
        }

        int restoreWaveFile(const juce::String& path) override { return -3; }

        juce::WaitableEvent entered;
        juce::WaitableEvent release;
    };
}

TEST_CASE("IR commands publish latest finite targets before save without a view or default application",
          "[cycle][ir-modeller-runtime][headless][commands]") {
    auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    auto& effect = fixture.effect;
    auto& state = effect.parameters();
    REQUIRE(PresetJson::doubleProperty(ConvTest::state(effect), "postampTarget") == 1.0);
    REQUIRE(state.parameterValue(IrModeller::Postamp) == 0.0);
    REQUIRE(effect.getImpulseLength() == 0);
    effect.setEnabled(true);
    REQUIRE(effect.willBeEnabled());
    REQUIRE_FALSE(effect.isEnabled());
    fixture.applyDisplayedDefaults();
    REQUIRE(PresetJson::doubleProperty(ConvTest::state(effect), "postampTarget")
            == double(CycleDsp::irPostGain(0.0)));
    for (double target : { 0.35, 0.65 }) {
        effect.setParameter(IrModeller::Postamp, target);
        REQUIRE(state.parameterValue(IrModeller::Postamp) == target);
        REQUIRE(PresetJson::doubleProperty(ConvTest::state(effect), "postampTarget")
                == double(CycleDsp::irPostGain(target)));
    }
    const auto before = state.snapshot();
    REQUIRE_FALSE(effect.setParameter(IrModeller::Length, std::numeric_limits<double>::infinity()));
    REQUIRE_FALSE(effect.setParameter(IrModeller::Postamp, std::numeric_limits<double>::quiet_NaN()));
    REQUIRE_FALSE(effect.setParameter(IrModeller::Highpass, -std::numeric_limits<double>::infinity()));
    REQUIRE_FALSE(effect.setParameter(100, 0.5));
    REQUIRE(state.snapshot().revision == before.revision);
    effect.setParameter(IrModeller::Postamp, 1.1);
    REQUIRE(state.commandValue(IrModeller::Postamp) == 1.1);
    REQUIRE(state.parameterValue(IrModeller::Postamp) == 1.0);
    REQUIRE(PresetJson::doubleProperty(ConvTest::state(effect), "postampTarget")
            == double(CycleDsp::irPostGain(1.1)));
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messageManager);
}

TEST_CASE("IR owned oversampling memory supports the actual maximum impulse and real Effect process",
          "[cycle][ir-modeller-runtime][headless][resources][maximum-length]") {
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    fixture.applyDisplayedDefaults();
    auto& effect = fixture.effect;
    effect.setEnabled(true);
    effect.setParameter(IrModeller::Postamp, 0.5);
    REQUIRE(effect.setParameter(IrModeller::Length, 1.0));
    effect.updateParametersToTarget();
    juce::AudioSampleBuffer audio(2, fixture.blockSize);
    double energy {};
    for (int block = 0; block < 132; ++block) {
        audio.clear();
        if (block == 0) {
            audio.setSample(0, 0, 1.f);
            audio.setSample(1, 0, 0.5f);
        }
        effect.process(audio);
        const float level = Buffer<float>(audio, 0).normL2();
        REQUIRE(std::isfinite(level));
        energy += level;
    }
    REQUIRE(effect.getImpulseLength() == 16384);
    REQUIRE(effect.graphicProduct() != nullptr);
    REQUIRE(effect.graphicProduct()->impulse().size() == 16384);
    REQUIRE(std::isfinite(effect.graphicProduct()->impulse().normL2()));
    REQUIRE(energy > 0.0);
    effect.setEnabled(false);
    audio.clear();
    audio.setSample(0, 10, 0.25f);
    effect.process(audio);
    REQUIRE_FALSE(effect.isEnabled());
    REQUIRE(audio.getSample(0, 10) == 0.25f);
}

TEST_CASE("A trimmed 64-sample IR retains its negative Length command and actual processed response",
          "[cycle][ir-modeller-runtime][headless][wave][length]") {
    const auto file = IrModellerTestSupport::writeShortImpulseWave();
    HeadlessIrModeller fixture;
    fixture.applyDefaultMesh();
    fixture.applyDisplayedDefaults();
    auto& effect = fixture.effect;
    REQUIRE(effect.loadWaveFile(file.getFullPathName()) == 0);
    REQUIRE(effect.waveProduct() != nullptr);
    REQUIRE(effect.waveProduct()->samples().size() == 64);
    REQUIRE(effect.parameters().commandValue(IrModeller::Length) == IrModeller::calcKnobValue(64));
    REQUIRE(effect.parameters().parameterValue(IrModeller::Length) == 0.0);
    REQUIRE(effect.commandedImpulseLength() == 64);
    effect.setEnabled(true);
    effect.setParameter(IrModeller::Postamp, 0.5);
    effect.updateParametersToTarget();
    juce::AudioSampleBuffer audio(2, fixture.blockSize);
    audio.clear();
    audio.setSample(0, 0, 1.f);
    effect.process(audio);
    REQUIRE(effect.isEnabled());
    REQUIRE(effect.getImpulseLength() == 64);
    REQUIRE(std::isfinite(Buffer<float>(audio, 0).normL2()));
    REQUIRE(Buffer<float>(audio, 0).normL2() > 0.f);
}

TEST_CASE("IR JSON and XML serialize detached fixed values without holding the command gate",
          "[cycle][ir-modeller-runtime][headless][concurrency][codec]") {
    bool xml = false;
    SECTION("JSON") {
    }
    SECTION("XML") {
        xml = true;
    }
    HeadlessIrModeller fixture;
    auto& state = fixture.effect.parameters();
    state.setParameter(IrModeller::Postamp, 0.2);
    state.setWavePath("retained-path.wav");
    const auto before = state.writeJSON();
    juce::XmlElement beforeXML("Effects");
    state.writeXML(&beforeXML);
    BlockedSnapshot snapshot(state.snapshot());
    juce::var saved;
    juce::XmlElement savedXML("Effects");
    std::thread serializer([&] {
        if (xml) {
            snapshot.writeXML(&savedXML);
        } else {
            saved = snapshot.writeJSON();
        }
    });
    const bool entered = snapshot.entered.wait(2000);
    juce::WaitableEvent completed;
    std::thread commands([&] {
        fixture.effect.setParameter(IrModeller::Postamp, 0.75);
        fixture.effect.setEnabled(true);
        state.setWavePath("latest-path.wav");
        completed.signal();
    });
    const bool progressed = completed.wait(2000);
    snapshot.release.signal();
    commands.join();
    serializer.join();
    REQUIRE(entered);
    REQUIRE(progressed);
    REQUIRE(state.parameterValue(IrModeller::Postamp) == 0.75);
    REQUIRE(state.snapshot().wavePath == "latest-path.wav");
    if (xml) {
        REQUIRE(savedXML.toString() == beforeXML.toString());
    } else {
        REQUIRE(juce::JSON::toString(saved) == juce::JSON::toString(before));
    }
}

TEST_CASE("IR snapshot gate contains no deferred resource preparation",
          "[cycle][ir-modeller-runtime][headless][concurrency][capture]") {
    juce::CriticalSection commandLock;
    BlockedPreparation sink;
    IrModellerState state(sink, commandLock);
    std::thread command([&] { state.setParameter(IrModeller::Postamp, 0.6); });
    const bool entered = sink.entered.wait(2000);
    juce::WaitableEvent copied;
    IrModellerState::Snapshot captured;
    std::thread serializer([&] {
        captured = state.snapshot();
        copied.signal();
    });
    const bool progressed = copied.wait(2000);
    sink.release.signal();
    command.join();
    serializer.join();
    REQUIRE(entered);
    REQUIRE(progressed);
    REQUIRE(captured.parameterValue(IrModeller::Postamp) == 0.6);
}

TEST_CASE("IR fixed snapshot capture completes while real engine commands continue publishing",
          "[cycle][ir-modeller-runtime][headless][concurrency][capture]") {
    HeadlessIrModeller fixture;
    auto& state = fixture.effect.parameters();
    std::atomic<bool> stop { false };
    std::atomic<int> commands {};
    juce::WaitableEvent started;
    std::thread writer([&] {
        while (!stop.load()) {
            fixture.effect.setParameter(IrModeller::Postamp, 0.25);
            fixture.effect.setParameter(IrModeller::Postamp, 0.75);
            ++commands;
            started.signal();
        }
    });
    const bool running = started.wait(2000);
    std::uint64_t revision {};
    bool consistent = true;
    for (int index = 0; index < 1000; ++index) {
        const auto snapshot = state.snapshot();
        consistent &= snapshot.revision >= revision;
        const double value = snapshot.parameterValue(IrModeller::Postamp);
        consistent &= value == 0.25 || value == 0.75;
        revision = snapshot.revision;
        std::this_thread::yield();
    }
    stop.store(true);
    writer.join();
    REQUIRE(running);
    REQUIRE(commands.load() > 0);
    REQUIRE(consistent);
}
