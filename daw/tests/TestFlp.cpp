#include <catch2/catch_test_macros.hpp>

#include "Commands/Session.h"
#include "Import/Flp.h"

namespace {

using namespace juce;
using namespace Daw;

void block(MemoryOutputStream& stream, int id, const MemoryOutputStream& body) {
    stream.writeByte((char) id);
    auto length = body.getDataSize();
    while (length >= 128) {
        stream.writeByte((char) (128 | (length & 127)));
        length >>= 7;
    }
    stream.writeByte((char) length);
    stream.write(body.getData(), body.getDataSize());
}

void fixture(const File& file, bool truncated) {
    MemoryOutputStream events;
    events.writeByte(66);
    events.writeShort(144);
    events.writeByte(65);
    events.writeShort(3);
    MemoryOutputStream note;
    note.writeInt(12);
    note.writeShort(0);
    note.writeShort(2);
    note.writeInt(24);
    note.writeShort(63);
    note.writeRepeatedByte(0, 7);
    note.writeByte(92);
    note.writeShort(0);
    block(events, 224, note);

    MemoryOutputStream controls;
    for (int i = 0; i < 96; ++i) {
        controls.writeInt(i);
        controls.writeShort((short) 0x9001);
        controls.writeShort(2);
        controls.writeInt(i * i / 96);
    }
    block(events, 223, controls);
    events.writeByte(64);
    events.writeShort(2);
    MemoryOutputStream generator;
    generator.writeString("DirectWave");
    block(events, 201, generator);

    MemoryOutputStream playlist;
    for (int position : { 0, 192, 384 }) {
        playlist.writeInt(position);
        playlist.writeShort(20480);
        playlist.writeShort(20483);
        playlist.writeInt(96);
        playlist.writeRepeatedByte(0, 6);
        playlist.writeShort(position == 192 ? 0x2000 : 64);
        playlist.writeInt(0);
        playlist.writeInt(-1);
        playlist.writeInt(-1);
    }
    block(events, 233, playlist);
    if (truncated) {
        events.writeByte((char) 224);
        events.writeByte((char) 128);
    }
    MemoryOutputStream data;
    data.write("FLhd", 4);
    data.writeInt(6);
    data.writeShort(0);
    data.writeShort(1);
    data.writeShort(96);
    data.write("FLdt", 4);
    data.writeInt((int) events.getDataSize());
    data.write(events.getData(), events.getDataSize());
    REQUIRE(file.replaceWithData(data.getData(), data.getDataSize()));
}

TEST_CASE("Import preserves linked FL patterns and bounds CC curve error on an unassigned track", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile source(".flp"), cache(".xml"), output(".amr");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    const auto file = source.getFile();
    fixture(file, false);
    auto request = object({ { "type", "importFlp" }, { "path", file.getFullPathName() } });
    auto response = session.dispatch(request);
    INFO(JSON::toString(response));
    REQUIRE((bool) response["ok"]);
    REQUIRE(session.dirty());
    REQUIRE(response["data"]["report"].toString().contains("DirectWave"));
    REQUIRE(saveProject(session.project(), output.getFile(), {}).wasOk());
    Tree project;
    REQUIRE(readProject(output.getFile(), project).wasOk());
    REQUIRE((double) project["tempo"] == 144.);
    REQUIRE((bool) project["loop"]);
    REQUIRE((double) project["loopStart"] == 0.);
    REQUIRE((double) project["loopEnd"] == 5.);
    auto track = project.getChild(1);
    REQUIRE(track.getNumChildren() == 4);
    auto first = track.getChild(0);
    REQUIRE(first.hasProperty("patternId"));
    REQUIRE(track.getChild(1)["patternId"] == first["patternId"]);
    REQUIRE((double) track.getChild(1)["startBeat"] == 4.);
    auto note = first["notes"][0];
    REQUIRE((int) note["pitch"] == 63);
    REQUIRE((double) note["beat"] == 0.125);
    REQUIRE((double) note["duration"] == 0.25);
    REQUIRE((int) note["velocity"] == 92);

    auto cc = track.getChild(2)["cc"];
    REQUIRE(cc.size() >= 2);
    REQUIRE(cc.size() < 96);
    int right = 1;
    for (int i = 0; i <= 950; ++i) {
        const double beat = i / 960.;
        while (right + 1 < cc.size() && beat > (double) cc[right]["beat"]) {
            ++right;
        }
        auto a = cc[right - 1], b = cc[right];
        const double t = (beat - (double) a["beat"]) / ((double) b["beat"] - (double) a["beat"]);
        const double fit = (int) a["value"] + ((int) b["value"] - (int) a["value"]) * readBend(a["bend"]).value(t);
        const auto sourceValue = [](int tick) { return tick * tick / 96; };
        const double original = jmap((i % 10) / 10., (double) sourceValue(i / 10), (double) sourceValue(i / 10 + 1));
        REQUIRE(std::abs(fit - original) < 0.02 * 127);
    }
    const auto before = session.project();
    fixture(file, true);
    REQUIRE_FALSE((bool) session.dispatch(request)["ok"]);
    REQUIRE(session.project() == before);
}

TEST_CASE("FLP insert matches respect destination, slot bypass and scanner identity", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    PluginDescription description;
    description.name = "Delay";
    description.manufacturerName = "Amaranth";
    description.pluginFormatName = "VST3";
    description.fileOrIdentifier = "/test/Delay.vst3";
    description.isInstrument = false;
    catalog.plugins.addType(description);
    Flp::Song song;
    song.rack[2].insert = 5;
    song.effects = { { 5, 3, "Fruity Delay Bank" }, { 5, 4, "Fruity Delay 2" },
            { 0, 1, "Edison" }, { 6, 2, "Fruity Delay 3" } };
    song.bypassed.emplace(5, 3);
    auto project = newProject();
    Tree track("track", { { "name", "Lead" }, { "id", "track" } });
    project.appendChild(track, nullptr);
    Flp::installPlugins(song, catalog, { { 2, track } }, project);
    REQUIRE(effectSlots(track).size() == 1);
    REQUIRE(effectSlots(track).front()["name"].toString() == "Delay");
    REQUIRE(effectSlots(project.getChild(0)).empty());
    auto report = song.warnings.joinIntoString("\n");
    REQUIRE(report.contains("Edison - unmapped"));
    REQUIRE(report.contains("Fruity Delay Bank - bypassed"));
    REQUIRE(report.contains("Fruity Delay 3 - no direct route"));
}

TEST_CASE("Older FL block rows select compact notes independently of the current pattern", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile source(".flp"), cache(".xml");
    Catalog catalog(cache.getFile());
    MemoryOutputStream events, version;
    version.writeString("6.1.5");
    block(events, 199, version);
    events.writeByte(66);
    events.writeShort(120);
    events.writeByte(67);
    events.writeShort(2);
    for (int pattern : { 1, 2 }) {
        events.writeByte(65);
        events.writeShort((short) pattern);
        MemoryOutputStream note;
        note.writeInt(0);
        note.writeShort(16384);
        note.writeShort(0);
        note.writeInt(96);
        note.writeByte((char) (60 + pattern));
        note.writeByte(120);
        note.writeRepeatedByte(0, 3);
        note.writeByte(81);
        note.writeShort(0);
        block(events, 224, note);
    }
    const auto convert = [&] {
        MemoryOutputStream data;
        data.write("FLhd", 4);
        data.writeInt(6);
        data.writeShort(0);
        data.writeShort(1);
        data.writeShort(96);
        data.write("FLdt", 4);
        data.writeInt((int) events.getDataSize());
        data.write(events.getData(), events.getDataSize());
        REQUIRE(source.getFile().replaceWithData(data.getData(), data.getDataSize()));
        Tree project;
        Flp::importProject(source.getFile(), catalog, project);
        return project;
    };
    auto fallback = convert();
    REQUIRE((int) fallback.getChild(1).getChild(0)["notes"][0]["pitch"] == 62);
    REQUIRE((double) fallback["loopEnd"] == 1.);
    MemoryOutputStream blockRow;
    blockRow.writeInt(384);
    blockRow.writeInt(0x50000000);
    blockRow.writeInt(384);
    blockRow.writeInt(0x000378e6);
    blockRow.writeRepeatedByte(0, 12);
    block(events, 233, blockRow);
    auto project = convert();
    const auto clip = project.getChild(1).getChild(0);
    REQUIRE((double) clip["startBeat"] == 4.);
    REQUIRE((double) project["loopStart"] == 0.);
    REQUIRE((double) project["loopEnd"] == 8.);
    REQUIRE((int) clip["notes"][0]["pitch"] == 61);
    REQUIRE((int) clip["notes"][0]["velocity"] == 81);
}

}
