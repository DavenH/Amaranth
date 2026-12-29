#include <catch2/catch_test_macros.hpp>

#include "Hosting/BridgeTransport.h"
#include "Hosting/PluginHosting.h"

namespace {

using namespace juce;
using namespace Daw;

TEST_CASE("Hosting settings select just the named plugin and reject invalid profiles", "[daw][isolation]") {
    TemporaryFile file(".xml");
    PluginDescription instrument;
    instrument.name = "Glass";
    instrument.fileOrIdentifier = "AudioUnit:Synths/aumu,BNDL,FLAU";
    instrument.pluginFormatName = "AudioUnit";
    PluginDescription effect;
    effect.name = "Other";
    effect.fileOrIdentifier = "/effects/Other.vst3";
    effect.pluginFormatName = "VST3";
    const auto xml = file.getFile();
    REQUIRE(xml.replaceWithText(R"(<hosting>
        <plugin id="AudioUnit:Synths/aumu,BNDL,FLAU" mode="isolated" profile="fl-studio-macos" application="relative"/>
    </hosting>)"));
    CHECK(hostingRule(instrument, xml).error.isNotEmpty());
    CHECK_FALSE(hostingRule(effect, xml).isolated);
    CHECK(hostingRule(effect, xml).error.isEmpty());

    REQUIRE(xml.replaceWithText("<hosting><plugin id=\"" + effect.createIdentifierString()
            + "\" mode=\"isolated\"/></hosting>"));
    CHECK(hostingRule(effect, xml).isolated);
    CHECK_FALSE(hostingRule(instrument, xml).isolated);
    REQUIRE(xml.replaceWithText("<hosting><plugin id=\"" + effect.createIdentifierString() + "\" mode=\"typo\"/></hosting>"));
    CHECK(hostingRule(effect, xml).error.isNotEmpty());
}

#if JUCE_MAC
TEST_CASE("Isolated playback stays sample aligned through split blocks and a stalled worker", "[daw][isolation]") {
    TemporaryFile root;
    REQUIRE(root.getFile().createDirectory().wasOk());
    Bridge::Transport host(root.getFile());
    REQUIRE(host.open(true));
    Bridge::Transport worker(root.getFile());
    REQUIRE(worker.open(false));
    worker.shared->block = 8;
    worker.shared->inputs = 2;
    Bridge::Stream stream(host);
    AudioBuffer<float> audio(2, 8);
    MidiBuffer midi;
    const auto play = [&](int size, float value) {
        audio.setSize(2, size, false, false, true);
        FloatVectorOperations::fill(audio.getWritePointer(0), value, size);
        FloatVectorOperations::fill(audio.getWritePointer(1), -value, size);
        stream.process(audio, midi, {});
    };
    const auto finish = [&] {
        worker.shared->completed = worker.shared->submitted.load();
    };
    play(8, 1.f);
    finish();
    play(5, 2.f);
    finish();
    play(3, 3.f);
    finish();
    CHECK(audio.getMagnitude(0, 3) == 0.f);
    play(8, 4.f);
    CHECK(audio.getSample(1, 7) == -1.f);
    play(8, 5.f);
    CHECK(audio.getSample(0, 4) == 2.f);
    CHECK(audio.getSample(0, 5) == 3.f);
    CHECK(stream.misses == 0);

    play(8, 6.f);
    CHECK(audio.getMagnitude(0, 8) == 0.f);
    CHECK(stream.misses == 1);
    finish();
    play(8, 7.f);
    CHECK(audio.getSample(0, 0) == 5.f);
    for (int n = 0; n < 32; ++n) {
        play(8, 8.f);
    }
    CHECK(audio.getMagnitude(0, 8) == 0.f);
    CHECK(worker.shared->submitted.load() - worker.shared->completed.load() <= Bridge::capacity);
    finish();
    play(8, 9.f);
    CHECK(audio.getMagnitude(0, 8) == 0.f);
    play(8, 10.f);
    finish();
    play(8, 11.f);
    finish();
    play(8, 12.f);
    CHECK(audio.getSample(0, 0) == 10.f);
}
#endif

}
