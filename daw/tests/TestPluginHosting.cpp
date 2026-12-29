#include <catch2/catch_test_macros.hpp>

#include "Commands/Edits.h"
#include "Hosting/BridgeTransport.h"
#include "Hosting/PluginHosting.h"

namespace {

using namespace juce;
using namespace Daw;

TEST_CASE("Strata follows an effect name change at the same path through rollback", "[daw][builds]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), bundle(".vst3");
    PluginDescription old;
    old.name = "Amaranth Delay";
    old.manufacturerName = "Amaranth";
    old.pluginFormatName = "VST3";
    old.fileOrIdentifier = bundle.getFile().getFullPathName();
    old.uniqueId = 17;
    KnownPluginList scanned;
    scanned.addType(old);
    REQUIRE(scanned.createXml()->writeTo(cache.getFile()));

    auto project = newProject();
    Tree track("track"), slot("effect", { { "id", "insert" }, { "bypass", true } });
    project.appendChild(track, nullptr);
    track.appendChild(slot, nullptr);
    Catalog::link(slot, old, nullptr);
    const auto info = bundle.getFile().getChildFile("Contents/Resources/moduleinfo.json");
    REQUIRE(info.getParentDirectory().createDirectory().wasOk());
    const auto install = [&](String name) {
        auto type = object({ { "Category", "Audio Module Class" }, { "Vendor", "Amaranth" }, { "Name", name } });
        REQUIRE(info.replaceWithText(JSON::toString(object({ { "Classes", Array<var> { type } } }))));
    };
    install("Delay");
    Catalog catalog(cache.getFile());
    catalog.recoverMissing(project);
    CHECK(slot["name"].toString() == "Delay");
    CHECK(catalog.resolve(slot)->uniqueId == old.uniqueId);
    CHECK(catalog.resolve(slot)->fileOrIdentifier == old.fileOrIdentifier);

    install(old.name);
    TemporaryFile emptyCache(".xml");
    Catalog restored(emptyCache.getFile());
    restored.recoverMissing(project);
    CHECK(slot["plugin"].toString() == old.createIdentifierString());
    CHECK((bool) slot["bypass"]);
}

TEST_CASE("Strata recovers only a unique compatible publication and honours a development pin", "[daw][builds]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), folder;
    Catalog catalog(cache.getFile());
    auto project = newProject();
    Tree track("track", { { "id", "track" } });
    project.appendChild(track, nullptr);
    const auto add = [&](String name, bool published, int uid = 42) {
        const auto bundle = folder.getFile().getChildFile(name + ".vst3");
        const auto file = bundle.getChildFile("Contents/Resources/AmaranthBuild.json");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        const auto data = object({ { "published", published }, { "release", "1.0.0" }, { "build", 9 },
                { "fingerprint", String::repeatedString("a", 64) } });
        REQUIRE(file.replaceWithText(JSON::toString(data)));
        PluginDescription type;
        type.name = "Same name";
        type.pluginFormatName = "VST3";
        type.uniqueId = uid;
        type.fileOrIdentifier = bundle.getFullPathName();
        catalog.plugins.addType(type);
        return type;
    };
    const auto dev = add("workspace", false);
    const auto published = add("installed", true);
    add("wrong", true, 99);
    REQUIRE((bool) catalog.choices().front().build["published"]);
    Tree slot("effect", { { "id", "fx" }, { "bypass", true } });
    Catalog::link(slot, dev, nullptr);
    track.appendChild(slot, nullptr);
    UndoManager undo;
    EditResult result;
    const auto pin = object({ { "type", "pinPlugin" }, { "trackId", "track" },
            { "slotId", "fx" }, { "pinned", true } });
    REQUIRE(edit(project, pin, undo, catalog, result).wasOk());
    REQUIRE(File(dev.fileOrIdentifier).deleteRecursively());
    catalog.recoverMissing(project);
    REQUIRE(slot["plugin"].toString() == dev.createIdentifierString());
    REQUIRE(undo.undo());
    const auto duplicate = add("another", true);
    catalog.recoverMissing(project);
    REQUIRE(slot["plugin"].toString() == dev.createIdentifierString());
    REQUIRE(File(duplicate.fileOrIdentifier).deleteRecursively());
    catalog.plugins.removeType(dev);
    catalog.recoverMissing(project);
    REQUIRE(slot["plugin"].toString() == published.createIdentifierString());
    REQUIRE((bool) slot["bypass"]);
}

TEST_CASE("A cached VST3 module keeps its loaded build when a newer one replaces it", "[daw][builds]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    const auto original = object({ { "release", "0.1.0" }, { "build", 1 }, { "fingerprint", "original" } });
    const auto update = object({ { "release", "0.1.0" }, { "build", 2 }, { "fingerprint", "update" } });
    const auto first = catalog.identifyLoaded("synth", "0.1.0.1", original);
    const auto second = catalog.identifyLoaded("synth", "0.1.0.1", update);
    REQUIRE(second["fingerprint"].toString() == "original");
    REQUIRE_FALSE(PluginBuild::differs(first, second));
    REQUIRE(PluginBuild::differs(second, update));
    REQUIRE_FALSE(PluginBuild::differs(update, catalog.identifyLoaded("synth", "0.1.0.2", update)));
}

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
