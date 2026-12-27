#include <catch2/catch_test_macros.hpp>

#include "Project/AudioAsset.h"
#include "UI/Workspace.h"

namespace {
using namespace juce;
using namespace Daw;

struct AudioFixture {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache { ".xml" };
    TemporaryFile source { ".wav" };
    Catalog catalog { cache.getFile() };
    Session session { catalog };

    void write(int channels = 2, int hz = 48000) {
        AudioBuffer<float> signal(channels, hz);
        for (int i = 0; i < hz; ++i) {
            signal.setSample(0, i, i < hz / 4 ? 0.125f : 0.25f);
            if (channels == 2) {
                signal.setSample(1, i, -0.25f);
            }
        }
        auto file = source.getFile().createOutputStream();
        WavAudioFormat wav;
        std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(file.get(), hz, channels, 24, {}, 0));
        REQUIRE(writer);
        file.release();
        REQUIRE(writer->writeFromAudioSampleBuffer(signal, 0, hz));
    }

    var run(var cmd) {
        const auto result = session.dispatch(cmd);
        INFO(result["message"].toString().toStdString());
        REQUIRE((bool) result["ok"]);
        return result["data"];
    }

    void add() {
        run(object({ { "type", "addTrack" }, { "trackId", "audio" } }));
        run(object({ { "type", "createAudioClip" }, { "trackId", "audio" }, { "clipId", "one" },
                { "path", source.getFile().getFullPathName() } }));
    }

    AudioBuffer<float> play(double beat, int length = 64) {
        session.audio().seek(beat, true);
        AudioBuffer<float> result(2, length);
        session.audio().process(result);
        return result;
    }
};

TEST_CASE_METHOD(AudioFixture, "Audio overlaps sum at exact boundaries and survive edits and archive", "[daw][clips]") {
    write();
    add();
    run(object({ { "type", "duplicateClip" }, { "clipId", "one" }, { "newId", "two" }, { "startBeat", 1. } }));
    auto first = locate(session.project(), "one");
    auto second = locate(session.project(), "two");
    REQUIRE(AudioAsset::from(first) == AudioAsset::from(second));
    REQUIRE_FALSE(first.hasProperty("patternId"));
    auto block = play(1. - 1. / 24000.);
    REQUIRE(block.getSample(0, 0) == 0.25f);
    REQUIRE(block.getSample(0, 1) == 0.375f);
    REQUIRE(block.getSample(1, 1) == -0.5f);
    run(object({ { "type", "setAudioClip" }, { "clipId", "two" }, { "gain", -6.020599913 },
            { "offsetFrames", 12000 }, { "durationFrames", 24000 }, { "rootNote", 50 } }));
    REQUIRE(play(1.).getSample(0, 0) == 0.375f);
    REQUIRE(play(2.).getMagnitude(0, 64) == 0.f);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "setAudioClip" }, { "clipId", "two" },
            { "offsetFrames", 30000 } }))["ok"]);
    REQUIRE_FALSE((bool) session.dispatch(object({ { "type", "setAudioClip" }, { "clipId", "two" },
            { "rootNote", 128 } }))["ok"]);
    run(object({ { "type", "setTempo" }, { "tempo", 60. } }));
    REQUIRE((double) second["lengthBeats"] == 0.5);
    REQUIRE((double) second["offset"] == 0.25);
    run(object({ { "type", "undo" } }));
    REQUIRE((double) second["lengthBeats"] == 1.);
    run(object({ { "type", "splitClip" }, { "clipId", "two" }, { "startBeat", 1.25 }, { "newId", "three" } }));
    REQUIRE((int) locate(session.project(), "three")["offsetFrames"] == 18000);
    REQUIRE(play(1.25).getSample(0, 0) == 0.375f);
    TemporaryFile project(".amr");
    const auto path = project.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", path } }));
    run(object({ { "type", "openProject" }, { "path", path } }));
    REQUIRE((int) locate(session.project(), "two")["rootNote"] == 50);
    REQUIRE(play(1.25).getSample(0, 0) == 0.375f);
    REQUIRE(source.getFile().deleteFile());
    run(object({ { "type", "openProject" }, { "path", path } }));
    REQUIRE_FALSE(session.audio().errors.isEmpty());
    REQUIRE(play(1.25).getMagnitude(0, 64) == 0.f);
}

TEST_CASE_METHOD(AudioFixture, "Mono resampling follows seek, loop and offline rendering", "[daw][clips]") {
    write(1, 44100);
    add();
    run(object({ { "type", "setLoop" }, { "enabled", true }, { "startBeat", 0. }, { "endBeat", 2. } }));
    auto block = play(2. - 32. / 24000., 160);
    REQUIRE(block.getSample(0, 0) == block.getSample(1, 0));
    REQUIRE(std::abs(block.getSample(1, 0) - 0.25f) < 0.0001f);
    REQUIRE(std::abs(block.getSample(0, 120) - 0.125f) < 0.0001f);
    TemporaryFile output(".wav");
    auto job = run(object({ { "type", "renderAudio" }, { "path", output.getFile().getFullPathName() },
            { "endBeat", 2. }, { "tailSeconds", 0 }, { "blockSize", 127 } }));
    var result;
    for (int i = 0; i < 100; ++i) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
        result = run(object({ { "type", "getRenderStatus" }, { "jobId", job["jobId"] } }));
        if (result["status"].toString() != "running") {
            break;
        }
    }
    REQUIRE(result["status"].toString() == "done");
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatReader> reader(wav.createReaderFor(output.getFile().createInputStream().release(), true));
    REQUIRE(reader);
    REQUIRE(reader->lengthInSamples == 48000);
    AudioBuffer<float> audio(2, 48000);
    REQUIRE(reader->read(&audio, 0, 48000, 0, true, true));
    const auto live = play(0, 48000);
    for (int channel = 0; channel < 2; ++channel) {
        audio.addFrom(channel, 0, live, channel, 0, 48000, -1.f);
    }
    REQUIRE(audio.getMagnitude(0, 48000) < 0.000001f);
}
}
