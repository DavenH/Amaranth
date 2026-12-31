#include <chrono>
#include <iostream>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include "Project/AudioAsset.h"
#include "Project/RevisionStore.h"
#include "UI/SampleBrowser.h"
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

    void write(int channels = 2, int hz = 48000, int seconds = 1) {
        AudioBuffer<float> signal(channels, hz * seconds);
        for (int i = 0; i < signal.getNumSamples(); ++i) {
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
        REQUIRE(writer->writeFromAudioSampleBuffer(signal, 0, signal.getNumSamples()));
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

TEST_CASE_METHOD(AudioFixture, "History playback changes the device mix and follows the live loop",
        "[daw][history][audition]") {
    write(1);
    add();
    const auto log = run(object({ { "type", "inspectEditHistory" } }));
    const auto audible = object({ { "editId", log["entries"].getArray()->getLast()["id"] } });
    const auto silent = object({ { "editId", log["baseId"] } });
    run(object({ { "type", "setMute" }, { "trackId", "audio" }, { "mute", true } }));
    run(object({ { "type", "setLoop" }, { "enabled", true }, { "startBeat", .25 }, { "endBeat", 1. } }));
    const auto selection = session.selection();
    const int revision = session.revision();
    auto& device = static_cast<AudioSource&>(session);
    AudioBuffer<float> block(2, 128);
    const auto render = [&] { device.getNextAudioBlock({ &block, 0, block.getNumSamples() }); };
    String status;
    const auto listen = [&](const var& point) {
        status = "waiting";
        session.auditionHistory(point, [&](String error) { status = error; });
        INFO(status.toStdString());
        REQUIRE(status.isEmpty());
    };
    session.audio().seek(1. - 32. / 24000., true);
    listen(audible);
    const auto* first = &session.transport();
    REQUIRE(first != &session.audio());
    render();
    REQUIRE(std::abs(block.getSample(0, 0) - .25f) < .0001f);
    REQUIRE(std::abs(block.getSample(0, 32) - .125f) < .0001f);
    REQUIRE(std::abs(session.audibleBeat() - (.25 + 96. / 24000.)) < 1.e-8);
    const auto beat = session.audibleBeat();
    listen(silent);
    REQUIRE(session.audibleBeat() == beat);
    render();
    REQUIRE(block.getMagnitude(0, 128) == 0.f);
    REQUIRE(session.audibleBeat() > beat);
    device.prepareToPlay(64, 44100.);
    listen(audible);
    REQUIRE(&session.transport() == first);
    REQUIRE(session.transport().sampleRate() == 44100.);
    run(object({ { "type", "seek" }, { "beat", .75 } }));
    render();
    REQUIRE(std::abs(block.getSample(0, 0) - .25f) < .0001f);
    const auto last = session.audibleBeat();
    session.endHistoryAudition();
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE(session.playRequested());
    REQUIRE(session.audibleBeat() == last);
    render();
    REQUIRE(block.getMagnitude(0, 128) == 0.f);
    REQUIRE(session.revision() == revision);
    REQUIRE(session.selection() == selection);

    REQUIRE(source.getFile().deleteFile());
    listen(silent);
    String failure;
    session.auditionHistory(audible, [&](String error) { failure = error; });
    REQUIRE(failure.isNotEmpty());
    REQUIRE(&session.transport() == &session.audio());
    REQUIRE(session.playRequested());
}

TEST_CASE_METHOD(AudioFixture, "Ducker follows the selected source across solo, bypass and offline render", "[connections]") {
    write();
    add();
    run(object({ { "type", "addTrack" }, { "trackId", "key" } }));
    run(object({ { "type", "createAudioClip" }, { "trackId", "key" },
            { "path", source.getFile().getFullPathName() } }));
    run(object({ { "type", "setSolo" }, { "trackId", "audio" }, { "solo", true } }));
    run(object({ { "type", "addConnection" }, { "trackId", "audio" }, { "slotId", "link" },
            { "connection", "duck" }, { "peerId", "key" }, { "attack", 0. }, { "amount", 24. } }));
    const auto expected = .25f * Decibels::decibelsToGain(-6.f);
    REQUIRE(std::abs(play(0).getMagnitude(0, 64) - expected) < .001f);
    run(object({ { "type", "setTrackGain" }, { "trackId", "key" }, { "gain", -60. } }));
    REQUIRE(std::abs(play(0).getMagnitude(0, 64) - expected) < .001f);
    run(object({ { "type", "setConnection" }, { "trackId", "audio" }, { "slotId", "link" }, { "post", true } }));
    REQUIRE(play(0).getMagnitude(0, 64) > .249f);
    run(object({ { "type", "setTrackGain" }, { "trackId", "key" }, { "gain", 0. } }));
    REQUIRE(std::abs(play(0).getMagnitude(0, 64) - expected) < .001f);
    session.audio().setLowLatency(true);
    REQUIRE(std::abs(play(0).getMagnitude(0, 64) - expected) < .001f);
    session.audio().setLowLatency(false);
    auto offline = std::make_shared<Engine>(48000., 64, true);
    offline->load(session.project(), catalog, [] {});
    offline->seek(0, true);
    AudioBuffer<float> result(2, 64);
    offline->process(result);
    REQUIRE(std::abs(result.getMagnitude(0, 64) - expected) < .001f);
    run(object({ { "type", "bypassEffect" }, { "trackId", "audio" }, { "slotId", "link" }, { "bypass", true } }));
    REQUIRE(play(0).getMagnitude(0, 64) > .249f);
}

TEST_CASE_METHOD(AudioFixture, "Gain link isolates a kit lane and a Room send produces a separate return", "[connections]") {
    write();
    add();
    run(object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    run(object({ { "type", "setSteps" }, { "trackId", "kit" }, { "steps", true } }));
    const auto note = object({ { "beat", 0. }, { "duration", .125 }, { "pitch", 36 }, { "velocity", 127 } });
    run(object({ { "type", "createClip" }, { "trackId", "kit" }, { "startBeat", 0. }, { "lengthBeats", 4 }, { "notes", Array<var> { note } } }));
    run(object({ { "type", "setSolo" }, { "trackId", "audio" }, { "solo", true } }));
    run(object({ { "type", "addConnection" }, { "trackId", "audio" }, { "slotId", "gain" },
            { "connection", "link" }, { "peerId", "kit" }, { "sourceLane", 1 }, { "attack", 0. } }));
    REQUIRE(play(0).getSample(1, 63) < -.249f);
    run(object({ { "type", "setConnection" }, { "trackId", "audio" }, { "slotId", "gain" }, { "sourceLane", 0 } }));
    REQUIRE(play(0).getSample(1, 63) > -.24f);
    run(object({ { "type", "addConnection" }, { "trackId", "audio" }, { "connection", "send" } }));
    const String room = session.project().getChildWithProperty("room", true)["id"];
    play(0);
    AudioBuffer<float> block(2, 128);
    for (int i = 0; i < 24; ++i) {
        session.audio().process(block);
    }
    REQUIRE(session.audio().peak(room, 0) > .001f);
}

TEST_CASE_METHOD(AudioFixture, "Track volume mutes audio across save, undo and reload", "[daw][clips][mix]") {
    write();
    add();
    TemporaryFile file(".amr");
    run(object({ { "type", "createAutomationClip" }, { "trackId", "audio" }, { "controller", trackVolume },
            { "startBeat", 0. }, { "lengthBeats", 2. },
            { "cc", Array<var> { controlEvent({ trackVolume, 0, 0. }, 0.) } } }));
    REQUIRE(play(0).getMagnitude(0, 64) == 0.f);
    run(object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
    run(object({ { "type", "undo" } }));
    REQUIRE(play(0).getMagnitude(0, 64) > 0.f);
    run(object({ { "type", "openProject" }, { "path", file.getFile().getFullPathName() } }));
    REQUIRE(play(0).getMagnitude(0, 64) == 0.f);
    REQUIRE(play(0).getSample(1, 0) == 0.f);
}

TEST_CASE_METHOD(AudioFixture, "Decoded audio is budgeted until the last playback reference goes away", "[daw][clips]") {
    write(1, 44100);
    auto budget = std::make_shared<AudioAsset::Budget>((44100 + 48000) * sizeof(float));
    String failure;
    auto asset = AudioAsset::read(source.getFile(), &failure, budget);
    REQUIRE(asset);
    REQUIRE(asset->atRate(44100.) == asset->samples);
    auto prepared = asset->atRate(48000.);
    REQUIRE(prepared);
    REQUIRE(asset->atRate(48000.) == prepared);
    REQUIRE_FALSE(asset->atRate(96000.));
    REQUIRE_FALSE(AudioAsset::read(source.getFile(), &failure, budget));
    REQUIRE(failure == AudioAsset::memoryError);
    asset = nullptr;
    auto second = AudioAsset::read(source.getFile(), nullptr, budget);
    REQUIRE(second);
    REQUIRE_FALSE(second->atRate(48000.));
    prepared.reset();
    REQUIRE(second->atRate(48000.));
}

TEST_CASE_METHOD(AudioFixture, "An over-budget playback conversion rolls back the entire import", "[daw][clips]") {
    write(1, 44100);
    auto budget = std::make_shared<AudioAsset::Budget>(44100 * sizeof(float));
    auto asset = AudioAsset::read(source.getFile(), nullptr, budget);
    REQUIRE(asset);
    const auto version = session.revision();
    Array<var> commands;
    commands.add(object({ { "type", "addTrack" }, { "trackId", "audio" } }));
    commands.add(object({ { "type", "createAudioClip" }, { "trackId", "audio" },
            { "path", source.getFile().getFullPathName() }, { "preparedAudio", var(asset.get()) } }));
    const auto result = session.dispatch(object({ { "type", "batch" }, { "commands", commands } }));
    REQUIRE_FALSE((bool) result["ok"]);
    REQUIRE(result["message"].toString() == AudioAsset::memoryError);
    REQUIRE_FALSE(locate(session.project(), "audio").isValid());
    REQUIRE(session.revision() == version);
    REQUIRE_FALSE(session.busy());
    add();
    REQUIRE(play(0).getMagnitude(0, 64) > 0.f);
}

TEST_CASE_METHOD(AudioFixture, "A failed export leaves live audio intact and never writes a partial mix", "[daw][clips]") {
    write(1);
    auto budget = std::make_shared<AudioAsset::Budget>(48000 * sizeof(float));
    auto asset = AudioAsset::read(source.getFile(), nullptr, budget);
    REQUIRE(asset);
    run(object({ { "type", "addTrack" }, { "trackId", "audio" } }));
    run(object({ { "type", "createAudioClip" }, { "trackId", "audio" },
            { "path", source.getFile().getFullPathName() }, { "preparedAudio", var(asset.get()) } }));
    TemporaryFile output(".wav");
    auto job = run(object({ { "type", "renderAudio" }, { "path", output.getFile().getFullPathName() },
            { "sampleRate", 96000 } }));
    const auto result = run(object({ { "type", "getRenderStatus" }, { "jobId", job["jobId"] } }));
    REQUIRE(result["status"].toString() == "failed");
    REQUIRE(result["error"].toString() == AudioAsset::memoryError);
    REQUIRE_FALSE(output.getFile().exists());
    REQUIRE(play(0).getMagnitude(0, 64) == 0.125f);
}

TEST_CASE_METHOD(AudioFixture, "A replaced recording cannot be inserted using its stale preview", "[daw][clips]") {
    write(1);
    auto asset = AudioAsset::read(source.getFile());
    REQUIRE(asset);
    REQUIRE(source.getFile().deleteFile());
    write(2);
    run(object({ { "type", "addTrack" }, { "trackId", "audio" } }));
    const auto result = session.dispatch(object({ { "type", "createAudioClip" }, { "trackId", "audio" },
            { "path", source.getFile().getFullPathName() }, { "preparedAudio", var(asset.get()) } }));
    REQUIRE_FALSE((bool) result["ok"]);
    REQUIRE(result["message"].toString().contains("Recording changed"));
}

TEST_CASE_METHOD(AudioFixture, "Sample audition stays independent of transport, project and export", "[daw][browser]") {
    write(1);
    auto asset = AudioAsset::read(source.getFile());
    REQUIRE(asset);
    const auto version = session.revision();
    AudioBuffer<float> output(2, 32);
    auto& device = static_cast<AudioSource&>(session);
    session.audition.setGain(0.f);
    session.audition.start(asset->samples, 48000., { 11992, 12012 });
    device.getNextAudioBlock({ &output, 0, 16 });
    REQUIRE(output.getSample(0, 7) == 0.125f);
    REQUIRE(output.getSample(1, 8) == 0.25f);
    REQUIRE(session.audition.position() == 12008);
    session.audio().process(output);
    REQUIRE(output.getMagnitude(0, 32) == 0.f);
    REQUIRE(session.audition.position() == 12008);
    device.getNextAudioBlock({ &output, 2, 16 });
    REQUIRE(output.getSample(1, 5) == 0.25f);
    REQUIRE(output.getSample(1, 6) == 0.f);
    REQUIRE(session.audition.position() == -1);
    session.audition.start(asset->samples, 48000., { 0, 1000 }, -6.0206f);
    device.getNextAudioBlock({ &output, 0, 32 });
    REQUIRE(std::abs(output.getSample(0, 0) - 0.0625f) < 1.e-6f);
    session.audition.setClipGain(0.f);
    device.getNextAudioBlock({ &output, 0, 32 });
    REQUIRE(output.getSample(0, 0) == 0.125f);
    session.audition.start(asset->samples, 48000., { 0, 1000 });
    session.audition.stop();
    device.getNextAudioBlock({ &output, 0, 32 });
    REQUIRE(output.getMagnitude(0, 32) == 0.f);
    REQUIRE(session.revision() == version);
    REQUIRE_FALSE(session.dirty());
    REQUIRE(session.audio().position.load() == 0.);
}

static void waitForSearch(SampleLibrary& library) {
    for (int i = 0; i < 200 && !library.publishFilter(); ++i) {
        Thread::sleep(5);
    }
    REQUIRE_FALSE(library.searching());
}

struct SamplePack {
    TemporaryFile temp;
    File root = temp.getFile();
    File recent = root.getChildFile("recent.txt");
    File settings = recent.withFileExtension("samples");
    File kit = root.getChildFile("Packs/Kit");
    File kick = kit.getChildFile("Kick 2.wav");

    void populate(const File& wav) {
        REQUIRE(kit.createDirectory().wasOk());
        REQUIRE(wav.copyFileTo(kick));
        REQUIRE(wav.copyFileTo(kit.getChildFile("Kick 10.wav")));
        REQUIRE(wav.copyFileTo(root.getChildFile("Bed.wav")));
        REQUIRE(settings.replaceWithText(JSON::toString(object({ { "folder", root.getFullPathName() } }))));
    }

    ~SamplePack() { root.deleteRecursively(); }
};

TEST_CASE_METHOD(AudioFixture, "History shares recordings and states and verifies them before recall", "[daw][history]") {
    SamplePack pack;
    write();
    add();
    run(object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    run(object({ { "type", "setSteps" }, { "trackId", "kit" }, { "steps", true } }));
    run(object({ { "type", "setKitSample" }, { "trackId", "kit" }, { "lane", 0 },
            { "path", source.getFile().getFullPathName() } }));
    auto project = session.project();
    auto master = find(project, "master");
    const MemoryBlock block("a\0b", 3);
    for (auto id : { "a", "b", "empty" }) {
        Tree slot("effect", { { "id", id }, { "plugin", "missing" },
                { "state", var(String(id) == "empty" ? MemoryBlock() : block) } });
        master.appendChild(slot, nullptr);
    }
    RevisionStore store(pack.root);
    String first, again, edited;
    REQUIRE(store.capture(project, "one", first).wasOk());
    REQUIRE(source.getFile().deleteFile());
    REQUIRE(store.capture(project, "one", again).wasOk());
    REQUIRE(again == first);
    project.setProperty("tempo", 150., nullptr);
    REQUIRE(store.capture(project, "one", edited).wasOk());
    REQUIRE(edited != first);
    const auto objects = pack.root.getChildFile("objects");
    const auto media = pack.root.getChildFile("media");
    REQUIRE(objects.getNumberOfChildFiles(File::findFiles) == 4);
    REQUIRE(media.getNumberOfChildFiles(File::findFiles) == 1);

    RevisionStore reopened(pack.root);
    Tree recalled;
    REQUIRE(reopened.read(first, recalled).wasOk());
    REQUIRE((double) recalled["tempo"] == 120.);
    REQUIRE(recalled["selectedClip"].toString() == "one");
    REQUIRE(locate(recalled, "b")["state"] == var(block));
    REQUIRE(locate(recalled, "empty")["state"].isBinaryData());
    auto clip = locate(recalled, "one");
    REQUIRE(AudioAsset::from(clip));
    REQUIRE(AudioAsset::from(clip) == AudioAsset::from(find(recalled, "kit").getChildWithName("kitSample")));
    REQUIRE(AudioAsset::from(clip)->samples->getSample(0, 0) == .125f);
    const auto original = recalled;
    TemporaryFile backup;
    RevisionStore copy(backup.getFile());
    REQUIRE(reopened.copySnapshot(first, project["projectId"], copy).wasOk());
    REQUIRE_FALSE(backup.getFile().getChildFile("objects").getChildFile(edited).exists());
    SECTION("substituted state") {
        REQUIRE(objects.getChildFile(SHA256(block).toHexString()).replaceWithText("abc"));
    }
    SECTION("missing recording") {
        REQUIRE(File(clip["audioPath"].toString()).deleteFile());
    }
    SECTION("damaged manifest") {
        REQUIRE(objects.getChildFile(edited).replaceWithText("{}"));
    }
    TemporaryFile damaged;
    REQUIRE(reopened.copySnapshot(edited, project["projectId"], RevisionStore(damaged.getFile())).failed());
    Tree exported;
    REQUIRE(copy.read(first, exported).wasOk());
    REQUIRE(locate(exported, "a")["state"] == var(block));
    REQUIRE(AudioAsset::from(locate(exported, "one"))->samples->getSample(0, 0) == .125f);
    REQUIRE(reopened.read(edited, recalled).failed());
    REQUIRE(recalled == original);
    REQUIRE(reopened.read("../outside", recalled).failed());
}

TEST_CASE_METHOD(AudioFixture, "A Studio kit region plays in stereo through undo, reload and missing files", "[daw][steps]") {
    write();
    run(object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    run(object({ { "type", "setSteps" }, { "trackId", "kit" }, { "steps", true } }));
    auto kick = object({ { "beat", 0. }, { "duration", .125 }, { "pitch", 36 }, { "velocity", 127 } });
    run(object({ { "type", "createClip" }, { "clipId", "a" }, { "trackId", "kit" }, { "lengthBeats", 4 },
            { "startBeat", 0 }, { "notes", Array<var> { kick } } }));
    const auto path = source.getFile().getFullPathName();
    auto assign = object({ { "type", "setKitSample" }, { "trackId", "kit" }, { "lane", 0 },
            { "path", path }, { "offsetFrames", 13000 }, { "durationFrames", 24 } });
    auto& engine = session.audio();
    engine.prepareOutput(session.project(), 48000, 512);
    run(assign);
    REQUIRE(&engine == &session.audio());
    auto check = [&] {
        const auto audio = play(0);
        REQUIRE(std::abs(audio.getSample(0, 0) - .25f) < 1.e-5f);
        REQUIRE(std::abs(audio.getSample(1, 23) + .25f) < 1.e-5f);
        REQUIRE(audio.getMagnitude(24, 40) == 0.f);
    };
    check();
    run(object({ { "type", "setKitSample" }, { "trackId", "kit" }, { "lane", 0 }, { "reset", true } }));
    REQUIRE(play(0).getMagnitude(24, 40) > .1f);
    run(object({ { "type", "undo" } }));
    check();
    assign.getDynamicObject()->setProperty("durationFrames", 48001);
    REQUIRE_FALSE((bool) session.dispatch(assign)["ok"]);
    check();
    TemporaryFile project(".amr");
    const auto projectPath = project.getFile().getFullPathName();
    run(object({ { "type", "saveProject" }, { "path", projectPath } }));
    run(object({ { "type", "openProject" }, { "path", projectPath } }));
    check();
    REQUIRE(source.getFile().deleteFile());
    run(object({ { "type", "openProject" }, { "path", projectPath } }));
    REQUIRE(play(0).getMagnitude(0, 64) == 0.f);
    REQUIRE_FALSE(session.audio().errors.isEmpty());
}

TEST_CASE_METHOD(AudioFixture, "Clicking a Steps waveform assigns the selected range without creating a clip", "[daw][steps][ui]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    run(object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    run(object({ { "type", "setSteps" }, { "trackId", "kit" }, { "steps", true } }));
    run(object({ { "type", "createClip" }, { "trackId", "kit" }, { "clipId", "beat" },
            { "startBeat", 0 }, { "lengthBeats", 8 } }));
    Workspace view(session, pack.recent);
    view.setSize(980, 660);
    StepEditor* steps = nullptr;
    for (auto* child : view.getChildren()) {
        if (auto* grid = dynamic_cast<StepEditor*>(child)) {
            steps = grid;
        }
    }
    REQUIRE(steps);
    auto press = [](Component* target, Point<float> point, bool dragged = false) {
        const auto now = Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, target, target, now, point, now, 1, dragged);
    };
    auto click = press(steps, { 180.f, 76.f });
    steps->mouseDown(click);
    steps->mouseUp(click);
    auto* picker = dynamic_cast<SampleBrowser*>(Component::getCurrentlyModalComponent());
    REQUIRE(picker);
    AudioAsset::Ptr preview;
    for (int i = 0; i < 200 && !preview; ++i) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
        picker->withPreview(pack.root.getChildFile("Bed.wav"), [&](AudioAsset::Ptr audio) { preview = audio; });
    }
    REQUIRE(preview);
    for (auto* child : picker->getChildren()) {
        if (auto* button = dynamic_cast<TextButton*>(child); button && button->getButtonText() == "Auto on") {
            button->setToggleState(false, sendNotificationSync);
        }
    }
    const float right = (float) picker->getWidth() - 13;
    const auto begin = press(picker, { right - 243, 140.f }, true);
    auto end = begin.withNewPosition(Point<float>(right - 81, 140.f));
    picker->mouseDown(begin);
    picker->mouseDrag(end);
    picker->mouseUp(end);
    REQUIRE(picker->keyPressed(KeyPress(KeyPress::returnKey)));
    REQUIRE_FALSE(picker->isVisible());
    const auto track = find(session.project(), "kit");
    auto sample = track.getChildWithProperty("kitLane", 0);
    REQUIRE(AudioAsset::from(sample) == preview);
    REQUIRE((int) sample["durationFrames"] == 24000);
    REQUIRE(track.getNumChildren() == 2);
    REQUIRE(session.selection() == "beat");
    steps->mouseDown(click);
    steps->mouseUp(click);
    REQUIRE(picker->keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE(sample.isAChildOf(track));
}

TEST_CASE_METHOD(AudioFixture, "Steps reopens the assigned sample, folder and trim across lanes", "[daw][steps][browser][ui]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    const auto kick = pack.kit.getChildFile("Kick 10.wav");
    REQUIRE(kick.copyFileTo(pack.root.getChildFile(kick.getFileName())));
    run(object({ { "type", "addTrack" }, { "trackId", "kit" } }));
    run(object({ { "type", "setSteps" }, { "trackId", "kit" }, { "steps", true } }));
    run(object({ { "type", "createClip" }, { "trackId", "kit" }, { "clipId", "beat" },
            { "startBeat", 0 }, { "lengthBeats", 4 } }));
    run(object({ { "type", "setKitSample" }, { "trackId", "kit" }, { "lane", 0 },
            { "path", kick.getFullPathName() }, { "offsetFrames", 1234 }, { "durationFrames", 4567 } }));
    run(object({ { "type", "setKitSample" }, { "trackId", "kit" }, { "lane", 1 },
            { "path", source.getFile().getFullPathName() } }));
    Workspace view(session, pack.recent);
    StepEditor* steps = nullptr;
    for (auto* child : view.getChildren()) {
        if (auto* grid = dynamic_cast<StepEditor*>(child)) {
            steps = grid;
        }
    }
    REQUIRE(steps);
    steps->chooseSample(0);
    auto* picker = dynamic_cast<SampleBrowser*>(Component::getCurrentlyModalComponent());
    REQUIRE(picker);
    ListBox* folders = nullptr;
    ListBox* results = nullptr;
    TextEditor* search = nullptr;
    for (auto* child : picker->getChildren()) {
        if (child->getName() == "Sample folders") {
            folders = dynamic_cast<ListBox*>(child);
        } else if (child->getName() == "Sample results") {
            results = dynamic_cast<ListBox*>(child);
        } else if (auto* field = dynamic_cast<TextEditor*>(child)) {
            search = field;
        }
    }
    REQUIRE(folders);
    REQUIRE(results);
    REQUIRE(search);
    auto waitFor = [&](const File& file, int scope) {
        AudioAsset::Ptr asset;
        for (int i = 0; i < 200 && !asset; ++i) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
            if (folders->getSelectedRow() == scope && results->getSelectedRow() >= 0) {
                picker->withPreview(file, [&](AudioAsset::Ptr audio) { asset = audio; });
            }
        }
        REQUIRE(asset);
        REQUIRE(session.audition.position() == -1);
    };
    waitFor(kick, 4);
    REQUIRE(results->getSelectedRow() == 1);
    REQUIRE(results->getModel()->getNumRows() == 2);
    search->setText("Kick 2");
    waitFor(pack.kick, 4);
    REQUIRE(picker->keyPressed(KeyPress(KeyPress::escapeKey)));
    steps->chooseSample(1);
    REQUIRE(search->isEmpty());
    waitFor(source.getFile(), 2);
    REQUIRE(picker->keyPressed(KeyPress(KeyPress::escapeKey)));
    steps->chooseSample(0);
    waitFor(kick, 4);
    REQUIRE(results->getSelectedRow() == 1);
    REQUIRE(picker->keyPressed(KeyPress(KeyPress::returnKey)));
    const auto sample = find(session.project(), "kit").getChildWithProperty("kitLane", 0);
    REQUIRE(sample["audioPath"].toString() == kick.getFullPathName());
    REQUIRE((int) sample["offsetFrames"] == 1234);
    REQUIRE((int) sample["durationFrames"] == 4567);
}

TEST_CASE_METHOD(AudioFixture, "Browser cursor tracks audible frames and repaints only its strips", "[daw][browser][ui]") {
    write(1, 44100);
    SamplePack pack;
    pack.populate(source.getFile());
    SampleBrowser browser(session, pack.settings);
    browser.setSize(1392, 400);
    browser.setVisible(true);
    AudioAsset::Ptr asset;
    for (int i = 0; i < 200 && !asset; ++i) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
        browser.withPreview(pack.root.getChildFile("Bed.wav"), [&](AudioAsset::Ptr audio) { asset = audio; });
    }
    REQUIRE(asset);

    struct Damage final : CachedComponentImage {
        void paint(Graphics&) override {}
        void releaseResources() override {}
        bool invalidateAll() override {
            full = true;
            return false;
        }
        bool invalidate(const Rectangle<int>& area) override {
            regions.add(area);
            return false;
        }
        bool full = false;
        RectangleList<int> regions;
    };
    auto* damage = new Damage();
    browser.setCachedComponentImage(damage);
    auto& cue = session.audition;
    cue.start(asset->atRate(48000.), 48000., { 12000, 14400 });
    AudioBuffer<float> output(2, 2400);
    output.clear();
    cue.mix(output, 48000., 10.);
    REQUIRE(cue.position() == -1);
    REQUIRE(cue.audibleSeconds(9.9) == 0.25);
    browser.updateCursor(10.);
    REQUIRE(browser.auditioning());
    Image image(Image::RGB, browser.getWidth(), browser.getHeight(), true);
    Graphics graphics(image);
    browser.paint(graphics);

    for (int frame = 1; frame <= 2; ++frame) {
        damage->regions.clear();
        damage->full = false;
        const double now = 10. + frame / 60.;
        browser.updateCursor(now);
        REQUIRE_FALSE(damage->full);
        REQUIRE(damage->regions.getNumRectangles() == 2);
        for (auto strip : damage->regions) {
            REQUIRE(strip.getWidth() <= 3);
        }
        const auto strips = damage->regions.getBounds();
        const int y = strips.getY() + 5;
        const int oldX = strips.getX() + 1;
        const int newX = strips.getRight() - 2;
        REQUIRE(image.getPixelAt(oldX, y) == fold.copper);
        Graphics partial(image);
        partial.reduceClipRegion(damage->regions);
        browser.paint(partial);
        REQUIRE(image.getPixelAt(oldX, y) == fold.insetBackground);
        REQUIRE(image.getPixelAt(newX, y) == fold.copper);
        REQUIRE(std::abs(cue.audibleSeconds(now) - (0.25 + frame / 60.)) < 1.e-9);
    }
    browser.updateCursor(10.05);
    REQUIRE_FALSE(browser.auditioning());
    cue.start(asset->atRate(48000.), 48000., { 0, 48000 });
    REQUIRE(cue.audibleSeconds(11.) == 0.);
    browser.stop();
    REQUIRE(cue.audibleSeconds(11.) == -1.);
}

static void waitForIndex(SampleLibrary& library) {
    for (int i = 0; i < 200 && !library.publish(); ++i) {
        Thread::sleep(5);
    }
    REQUIRE_FALSE(library.scanning());
}

TEST_CASE_METHOD(AudioFixture, "Browser continues the same scan and publishes only the newest query", "[daw][browser]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    SampleLibrary library(pack.settings, 2);
    waitForIndex(library);
    REQUIRE(library.paused());
    REQUIRE(library.found() == 2);
    library.filter(0, {});
    waitForSearch(library);
    REQUIRE(library.size() == 2);
    const auto first = library.at(0).file;
    library.resume();
    REQUIRE(library.size() == 2);
    waitForIndex(library);
    REQUIRE_FALSE(library.paused());
    REQUIRE(library.found() == 3);
    library.filter(0, "nothing");
    library.filter(0, "kick");
    library.filter(0, {}, first);
    waitForSearch(library);
    REQUIRE(library.size() == 3);
    REQUIRE(library.selectedRow() >= 0);
    REQUIRE(library.at(library.selectedRow()).file == first);
    REQUIRE(library.at(0).file.getFileName() == "Bed.wav");
    REQUIRE(library.at(1).file == pack.kick);
    REQUIRE(library.at(2).file.getFileName() == "Kick 10.wav");
    library.scan(pack.root);
    library.cancel();
    REQUIRE_FALSE(library.publish());
    REQUIRE_FALSE(library.scanning());
    library.scan(pack.kit);
    waitForIndex(library);
    REQUIRE_FALSE(library.paused());
    REQUIRE(library.found() == 2);
}

TEST_CASE_METHOD(AudioFixture, "Folder totals match recursive browsing across pages and searches", "[daw][browser]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    REQUIRE(pack.kick.copyFileTo(pack.kit.getParentDirectory().getChildFile("Loop.wav")));
    auto other = pack.root.getChildFile("Packs Extra");
    REQUIRE(other.createDirectory().wasOk());
    REQUIRE(pack.kick.copyFileTo(other.getChildFile("Extra.wav")));
    REQUIRE(other.getChildFile("notes.txt").replaceWithText("ignored"));
    SampleLibrary library(pack.settings, 2);
    do {
        library.resume();
        waitForIndex(library);
        for (int i = 0; i < library.folders().size(); ++i) {
            library.filter(i + 3, {});
            waitForSearch(library);
            REQUIRE(library.folderCount(i) == library.size());
        }
    } while (library.paused());
    library.filter(0, "missing");
    waitForSearch(library);
    REQUIRE(library.size() == 0);
    REQUIRE(library.folders().size() == 3);
    auto checkTotal = [&](const String& path, int expected) {
        const int row = library.folders().indexOf(path);
        REQUIRE(row >= 0);
        REQUIRE(library.folderCount(row) == expected);
    };
    checkTotal("Packs", 3);
    checkTotal(pack.kit.getRelativePathFrom(pack.root), 2);
    checkTotal("Packs Extra", 1);
}

TEST_CASE_METHOD(AudioFixture, "Sample scopes follow folders, favorites and project membership", "[daw][browser]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    {
        SampleLibrary library(pack.settings);
        waitForIndex(library);
        library.filter(0, "KiCK kit");
        waitForSearch(library);
        REQUIRE(library.size() == 2);
        REQUIRE(library.at(0).file == pack.kick);
        library.filter(3, {});
        waitForSearch(library);
        REQUIRE(library.size() == 2);
        library.favorite(pack.kick);
        library.scan(pack.root);
        library.scan(pack.kit);
    }
    SampleLibrary restored(pack.settings);
    REQUIRE(restored.root() == pack.kit);
    restored.filter(1, {});
    waitForSearch(restored);
    REQUIRE(restored.size() == 1);
    REQUIRE(restored.at(0).file == pack.kick);
    add();
    REQUIRE(restored.updateProject(session.project()));
    restored.filter(2, {});
    waitForSearch(restored);
    REQUIRE(restored.size() == 1);
    REQUIRE(restored.at(0).file == source.getFile());
    REQUIRE(source.getFile().deleteFile());
    restored.filter(SampleLibrary::containingFolder, {}, source.getFile());
    waitForSearch(restored);
    REQUIRE(restored.selectedScope() == 2);
    REQUIRE(restored.selectedRow() == 0);
    REQUIRE(restored.at(0).file == source.getFile());
}

TEST_CASE_METHOD(AudioFixture, "Sample browser inserts trimmed ranges by drop and keyboard", "[daw][browser][ui]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    Workspace view(session, pack.recent);
    REQUIRE(view.keyPressed(KeyPress('B')));
    SampleBrowser* browser = nullptr;
    TextButton* samples = nullptr;
    for (auto* child : view.getChildren()) {
        if (auto* button = dynamic_cast<TextButton*>(child); button && button->getButtonText() == "Samples") {
            samples = button;
        }
        if (auto* panel = dynamic_cast<SampleBrowser*>(child)) {
            browser = panel;
        }
    }
    REQUIRE(browser);
    REQUIRE(samples);
    const auto buttonBounds = samples->getBounds();
    const auto title = Theme::boldFont(13.f);
    REQUIRE(buttonBounds.getX() >= 12 + GlyphArrangement::getStringWidthInt(title, "Arrangement") + 12);
    ListBox* results = nullptr;
    TextEditor* search = nullptr;
    TextButton* insert = nullptr;
    for (auto* control : browser->getChildren()) {
        if (control->getName() == "Sample results") {
            results = dynamic_cast<ListBox*>(control);
        }
        if (auto* field = dynamic_cast<TextEditor*>(control)) {
            search = field;
        }
        if (auto* button = dynamic_cast<TextButton*>(control)) {
            if (button->getButtonText() == "Auto on") {
                button->setToggleState(false, sendNotificationSync);
            } else if (button->getButtonText() == "Insert at playhead") {
                insert = button;
            }
        }
    }
    REQUIRE(results);
    REQUIRE(search);
    REQUIRE(insert);
    auto waitForRows = [&](int count) {
        for (int i = 0; i < 200 && (!insert->isEnabled() || results->getModel()->getNumRows() != count); ++i) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        REQUIRE(insert->isEnabled());
        REQUIRE(results->getModel()->getNumRows() == count);
    };
    waitForRows(3);
    REQUIRE(session.audition.position() == -1);
    search->setText("kit");
    waitForRows(2);
    REQUIRE(browser->keyPressed(KeyPress(KeyPress::downKey)));
    REQUIRE(results->getSelectedRow() == 1);
    waitForRows(2);
    AudioAsset::Ptr preview;
    REQUIRE(browser->withPreview(pack.kit.getChildFile("Kick 10.wav"), [&](AudioAsset::Ptr audio) { preview = audio; }));
    REQUIRE(preview);
    auto now = Time::getCurrentTime();
    Point<float> point(1051.f, 150.f);
    MouseEvent event(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, browser, browser, now, point, now, 1, true);
    browser->mouseDown(event);
    auto end = event.withNewPosition(Point<float>(1270.f, 150.f));
    browser->mouseDrag(end);
    browser->mouseUp(end);
    REQUIRE(session.audition.position() == -1);
    auto data = results->getModel()->getDragSourceDescription(results->getSelectedRows());
    DragAndDropTarget::SourceDetails drop(data, results, { 380, 150 });
    REQUIRE(view.isInterestedInDragSource(drop));
    view.itemDragMove(drop);
    view.itemDropped(drop);
    REQUIRE(samples->getBounds() == buttonBounds);
    auto clip = locate(session.project(), session.selection());
    REQUIRE(AudioAsset::from(clip) == preview);
    REQUIRE(clip["audioPath"].toString() == pack.kit.getChildFile("Kick 10.wav").getFullPathName());
    REQUIRE((double) clip["startBeat"] == 4.);
    REQUIRE((int) clip["offsetFrames"] == roundToInt(48000. * 110 / 438));
    REQUIRE((int) clip["durationFrames"] == 24000);
    run(object({ { "type", "undo" } }));
    REQUIRE_FALSE(clip.isAChildOf(session.project()));
    REQUIRE(results->keyPressed(KeyPress(KeyPress::returnKey)));
    clip = locate(session.project(), session.selection());
    REQUIRE(AudioAsset::from(clip) == preview);
    REQUIRE((double) clip["startBeat"] == 0.);
    REQUIRE((int) clip["durationFrames"] == 24000);
    REQUIRE(browser->keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE_FALSE(browser->isVisible());
    REQUIRE(view.keyPressed(KeyPress('B')));
    AudioAsset::Ptr reopened;
    REQUIRE(browser->withPreview(pack.kit.getChildFile("Kick 10.wav"), [&](AudioAsset::Ptr audio) { reopened = audio; }));
    waitForRows(2);
    REQUIRE(reopened == preview);
}

#if JUCE_USE_OGGVORBIS
TEST_CASE_METHOD(AudioFixture, "Browser identifies Ogg in a WAV-named take and preserves unrelated names", "[daw][browser]") {
    write();
    SamplePack pack;
    pack.populate(source.getFile());
    auto take = pack.kit.getChildFile("Hit_002bOGG.wav");
    auto file = take.createOutputStream();
    OggVorbisAudioFormat ogg;
    std::unique_ptr<AudioFormatWriter> writer(ogg.createWriterFor(file.get(), 44100, 1, 16, {}, 3));
    REQUIRE(writer);
    file.release();
    AudioBuffer<float> signal(1, 4096);
    signal.clear();
    REQUIRE(writer->writeFromAudioSampleBuffer(signal, 0, signal.getNumSamples()));
    writer.reset();
    auto native = pack.kit.getChildFile("Hit.ogg");
    REQUIRE(take.copyFileTo(native));
    REQUIRE(AudioAsset::read(native));
    REQUIRE(AudioAsset::read(take));
    SampleLibrary library(pack.settings);
    waitForIndex(library);
    library.filter(0, {});
    waitForSearch(library);
    for (int i = 0; i < 200 && !library.updateFormats(0, 10); ++i) {
        Thread::sleep(5);
    }
    REQUIRE(library.format(pack.kick) == "WAV");
    REQUIRE(library.name(pack.kick) == "Kick 2");
    REQUIRE(library.format(take) == "OGG");
    REQUIRE(library.name(take) == "Hit_002b");
    REQUIRE(library.name(native) == "Hit");
    REQUIRE(library.format(native) == "OGG");
}
#endif

TEST_CASE_METHOD(AudioFixture, "Inline clip editor moves and trims the source without moving the clip", "[daw][clips][ui]") {
    write();
    add();
    run(object({ { "type", "selectClip" }, { "clipId", "one" } }));
    TemporaryFile recent(".txt");
    Workspace view(session, recent.getFile());
    view.centreWithSize(988, 660);
    view.setAlwaysOnTop(true);
    view.addToDesktop(ComponentPeer::windowIsTemporary);
    view.setVisible(true);
    view.toFront(false);
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    auto* editor = dynamic_cast<ClipEditor*>(view.getComponentAt(400, 440));
    REQUIRE(editor);
    auto* preview = dynamic_cast<IconButton*>(editor->getComponentAt(58, 8));
    REQUIRE(preview);
    REQUIRE(preview->getBounds().getCentreY() == 21);
    REQUIRE(editor->getComponentAt(17, 33) == preview);
    const auto clip = locate(session.project(), "one");
    auto gesture = [&](int x, int dx, bool fine = false, bool cancel = false) {
        const auto now = Time::getCurrentTime();
        Point<float> point((float) x, 110.f);
        const int mods = ModifierKeys::leftButtonModifier | (fine ? ModifierKeys::altModifier : 0);
        MouseEvent down(Desktop::getInstance().getMainMouseSource(), point, mods,
                1.f, 0.f, 0.f, 0.f, 0.f, editor, editor, now, point, now, 1, true);
        editor->mouseDown(down);
        auto up = down.withNewPosition(point.translated((float) dx, 0.f));
        const auto revision = session.revision();
        editor->mouseDrag(up);
        REQUIRE(session.revision() == revision);
        if (cancel) {
            REQUIRE(editor->keyPressed(KeyPress(KeyPress::escapeKey)));
        }
        editor->mouseUp(up);
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    };
    gesture(14, 240);
    REQUIRE((int) clip["offsetFrames"] == 12000);
    REQUIRE((int) clip["durationFrames"] == 36000);
    gesture(974, -240);
    REQUIRE((int) clip["durationFrames"] == 24000);
    gesture(480, 700);
    REQUIRE((int) clip["offsetFrames"] == 24000);
    REQUIRE((int) clip["durationFrames"] == 24000);
    REQUIRE((double) clip["startBeat"] == 0.);
    run(object({ { "type", "undo" } }));
    MessageManager::getInstance()->runDispatchLoopUntil(15);
    REQUIRE((int) clip["offsetFrames"] == 12000);
    gesture(254, 1, true);
    REQUIRE((int) clip["offsetFrames"] == 12001);
    REQUIRE((int) clip["durationFrames"] == 23999);
    gesture(734, -250, false, true);
    REQUIRE((int) clip["durationFrames"] == 23999);
    gesture(734, -900);
    REQUIRE((int) clip["durationFrames"] == 1);

    auto* keys = dynamic_cast<KeyboardComponentBase*>(editor->getComponentAt(400, editor->getHeight() - 30));
    REQUIRE(keys);
    REQUIRE(keys->getX() == 250);
    REQUIRE(editor->getWidth() - keys->getRight() == 14);
    REQUIRE(editor->getHeight() - keys->getBottom() == 12);
    for (const int note : { 61, 63, 66, 68, 70 }) {
        const auto bounds = keys->getRectangleForKey(note);
        const auto hit = [&](float x) { return keys->getNoteAndVelocityAtPosition({ x, 10.f }).note; };
        REQUIRE(hit(bounds.getX() - 0.1f) == note - 1);
        REQUIRE(hit(bounds.getX() + 0.1f) == note);
        REQUIRE(hit(bounds.getRight() - 0.1f) == note);
        REQUIRE(hit(bounds.getRight() + 0.1f) == note + 1);
    }
    const auto now = Time::getCurrentTime();
    for (int note : { 0, 61, 127 }) {
        const auto key = keys->getRectangleForKey(note);
        Point<float> point(key.getCentreX(), key.getBottom() - 5.f);
        MouseEvent click(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, keys, keys, now, point, now, 1, false);
        keys->mouseDown(click);
        REQUIRE((int) clip["rootNote"] == note);
    }
    auto* knob = dynamic_cast<Slider*>(editor->getComponentAt(42, keys->getBounds().getCentreY()));
    REQUIRE(knob);
    REQUIRE(knob->getBounds().getCentreY() == keys->getBounds().getCentreY());
    REQUIRE(knob->keyPressed(KeyPress(KeyPress::downKey)));
    REQUIRE(std::abs((double) clip["gain"] + 0.1) < 1.e-6);
    run(object({ { "type", "undo" } }));
    REQUIRE((double) clip["gain"] == 0.);
    MessageManager::getInstance()->runDispatchLoopUntil(20);
    auto* field = dynamic_cast<TextEditor*>(editor->getComponentAt(900, 20));
    REQUIRE(field);
    field->setText("14200", false);
    field->onFocusLost();
    REQUIRE((int) clip["durationFrames"] == 2199);
    field->setText("100", false);
    field->onFocusLost();
    REQUIRE((int) clip["durationFrames"] == 2199);
    REQUIRE(field->getText() == "14200");
}

struct Latency {
    using Clock = std::chrono::steady_clock;
    std::vector<double> times;

    template<class Operation>
    void measure(Operation operation) {
        const auto start = Clock::now();
        operation();
        times.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    }

    void print(const char* label) {
        REQUIRE_FALSE(times.empty());
        std::sort(times.begin(), times.end());
        std::cout << label << " (ms) p50 " << times[times.size() / 2]
                << " p95 " << times[times.size() * 95 / 100] << " max " << times.back() << std::endl;
    }
};

TEST_CASE_METHOD(AudioFixture, "Measure audio arrangement while playing", "[.audio-clip-performance]") {
    auto path = SystemStats::getEnvironmentVariable("STRATA_BENCH_SAMPLE", {});
    if (path.isEmpty()) {
        write(2, 44100, 20);
        path = source.getFile().getFullPathName();
    }
    for (int tracks : { 4, 32 }) {
        run(object({ { "type", "newProject" } }));
        Array<var> commands;
        for (int i = 0; i < tracks; ++i) {
            const auto id = "track" + String(i);
            commands.add(object({ { "type", "addTrack" }, { "trackId", id } }));
            for (int j = 0; j < 32; ++j) {
                commands.add(object({ { "type", "createAudioClip" }, { "trackId", id }, { "path", path },
                        { "clipId", id + "-" + String(j) }, { "startBeat", j * 24. }, { "gain", i % 4 - 4. } }));
            }
        }
        run(object({ { "type", "batch" }, { "commands", commands } }));
        run(object({ { "type", "selectClip" }, { "clipId", "track0-1" } }));
        TemporaryFile recent(".txt");
        Workspace view(session, recent.getFile());
        const auto now = Time::getCurrentTime();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(), { 600, 165 }, {}, 0, 0, 0, 0, 0,
                &view, &view, now, { 600, 165 }, now, 1, false);
        view.mouseMagnify(event, 512.f / 96.f);
        Image surface(Image::RGB, 2784, 1744, true, SoftwareImageType());
        const auto paint = [&] {
            Graphics g(surface);
            g.addTransform(AffineTransform::scale(2.f));
            g.reduceClipRegion(336, 134, 1056, 248);
            view.paint(g);
        };
        Latency audio, redraw, scroll, zoom;
        std::atomic<bool> done { false };
        audio.times.reserve(5000);
        auto& engine = session.audio();
        engine.seek(160, true);
        std::thread callback([&] {
            AudioBuffer<float> output(2, 256);
            auto due = Latency::Clock::now();
            while (!done) {
                audio.measure([&] { engine.process(output); });
                due += std::chrono::microseconds(5333);
                std::this_thread::sleep_until(due);
            }
        });
        for (int i = 0; i < 32; ++i) {
            paint();
            MessageManager::getInstance()->runDispatchLoopUntil(12);
        }
        for (int i = 0; i < 120; ++i) {
            redraw.measure(paint);
            MouseWheelDetails wheel {};
            wheel.deltaX = i % 20 < 10 ? -0.025f : 0.025f;
            scroll.measure([&] {
                view.mouseWheelMove(event, wheel);
                paint();
            });
            MessageManager::getInstance()->runDispatchLoopUntil(3);
        }
        for (int i = 0; i < 120; ++i) {
            zoom.measure([&] {
                view.mouseMagnify(event, i % 60 < 30 ? 1.025f : 1.f / 1.025f);
                paint();
            });
            MessageManager::getInstance()->runDispatchLoopUntil(4);
        }
        done = true;
        callback.join();
        REQUIRE(engine.position.load() > 160.);
        std::cout << tracks << " tracks" << std::endl;
        audio.print("Audio block");
        redraw.print("Warm redraw");
        scroll.print("Scroll");
        zoom.print("Zoom");
    }
}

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

TEST_CASE_METHOD(AudioFixture, "Dropped audio shares one track and overlapping rows route clicks", "[daw][clips][ui]") {
    write();
    TemporaryFile recent(".txt");
    Workspace view(session, recent.getFile());
    const StringArray paths { source.getFile().getFullPathName() };
    REQUIRE(view.isInterestedInFileDrag(paths));
    view.filesDropped(paths, 336, 150);
    // A second drop can arrive before the pending layout update runs.
    const auto first = session.selection();
    REQUIRE(first.isNotEmpty());
    view.filesDropped(paths, 336, 160);
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    const auto second = session.selection();
    REQUIRE(second != first);
    REQUIRE(session.project().getNumChildren() == 2);
    REQUIRE(play(0.).getSample(1, 0) == -0.5f);
    auto click = [&](float y) {
        auto now = Time::getCurrentTime();
        Point<float> point(346.f, y);
        MouseEvent event(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, &view, &view, now, point, now, 1, false);
        view.mouseDown(event);
        view.mouseUp(event);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
        return session.selection();
    };
    REQUIRE(click(146.f) == first);
    REQUIRE(click(190.f) == second);
    run(object({ { "type", "undo" } }));
    MessageManager::getInstance()->runDispatchLoopUntil(25);
    REQUIRE(click(190.f) == first);
    REQUIRE(play(0.).getSample(1, 0) == -0.25f);
}

TEST_CASE_METHOD(AudioFixture, "Audio preview refines stereo peaks and preserves channel separation", "[daw][clips][ui]") {
    write();
    add();
    AudioPreview preview;
    preview.refresh(session.project());
    auto image = Image(Image::RGB, 256, 60, true, SoftwareImageType());
    auto paint = [&] {
        Graphics graphics(image);
        graphics.fillAll(Colours::black);
        graphics.setOpacity(0.08f);
        preview.paint(graphics, locate(session.project(), "one"), image.getBounds(), Colours::white,
                0., 187.5, AudioPreview::Style::FoldClip);
    };
    preview.zooming();
    for (int i = 0; i < 100 && !preview.updated(); ++i) {
        Thread::sleep(2);
    }
    paint();
    REQUIRE(image.getPixelAt(120, 30) != Colours::black);
    for (int i = 0; i < 200; ++i) {
        if (preview.updated()) {
            paint();
            if (image.getPixelAt(120, 30) == Colours::black) {
                break;
            }
        }
        Thread::sleep(3);
    }
    REQUIRE(image.getPixelAt(120, 30) == Colours::black);
    REQUIRE(image.getPixelAt(120, 22).getRed() > 200);
    REQUIRE(image.getPixelAt(120, 36).getRed() > 200);
}

TEST_CASE("Clip density follows the track and theme while shared step samples keep their tint", "[daw][clips][ui]") {
    ScopedJuceInitialiser_GUI gui;
    auto source = AudioAsset::generated(2048, 48000);
    // All 64 crossings per column traverse zero. Only four reach the outer band.
    for (int i = 0; i < source->samples->getNumSamples(); ++i) {
        source->samples->setSample(0, i, i % 2 ? -0.25f : i % 32 ? 0.25f : 0.75f);
    }
    AudioPreview preview;
    preview.setSource(source);
    const Colour copper(0xffed895f);
    const Colour blue(0xff96bcd9);
    using Style = AudioPreview::Style;
    auto paint = [&](Colour tint, Style style) {
        Image image(Image::ARGB, 32, 65, true, SoftwareImageType());
        Graphics g(image);
        preview.paint(g, source, image.getBounds(), tint, 0., 64., 1.f, style);
        return image;
    };
    auto sample = paint(copper, Style::Sample);
    for (int i = 0; i < 200 && !sample.getPixelAt(16, 32).isOpaque(); ++i) {
        Thread::sleep(3);
        if (preview.updated()) {
            sample = paint(copper, Style::Sample);
        }
    }
    const auto sparse = sample.getPixelAt(16, 16);
    REQUIRE(sample.getPixelAt(16, 32) == copper);
    REQUIRE(sparse.getAlpha() > 0);
    REQUIRE(sparse.getAlpha() < 160);

    const auto clip = paint(copper, Style::FoldClip);
    const auto low = clip.getPixelAt(16, 16);
    const auto peak = clip.getPixelAt(16, 32);
    REQUIRE(clip.getPixelAt(16, 0).isTransparent());
    REQUIRE(low.getBlue() > low.getRed());
    REQUIRE(peak.getPerceivedBrightness() > copper.getPerceivedBrightness());
    REQUIRE(paint(blue, Style::FoldClip).getPixelAt(16, 16) != low);
    REQUIRE(paint(blue, Style::MesaClip).getPixelAt(16, 32).getPerceivedBrightness() < 0.3f);
    REQUIRE(paint(copper, Style::FoldClip).getPixelAt(16, 16) == low);
    REQUIRE(paint(copper, Style::Sample).getPixelAt(16, 16) == sparse);
}

TEST_CASE_METHOD(AudioFixture, "Cutting resampled audio keeps every frame at an off-grid placement", "[daw][clips]") {
    write(1, 44100);
    add();
    run(object({ { "type", "moveClip" }, { "clipId", "one" }, { "startBeat", 0.00002 } }));
    const auto whole = play(0., 48001);
    run(object({ { "type", "splitClip" }, { "clipId", "one" }, { "startBeat", 0.50006 } }));
    auto pieces = play(0., 48001);
    pieces.addFrom(0, 0, whole, 0, 0, 48001, -1.f);
    REQUIRE(pieces.getMagnitude(0, 0, 48001) == 0.f);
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
