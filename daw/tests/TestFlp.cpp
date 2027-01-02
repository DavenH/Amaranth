#include <catch2/catch_test_macros.hpp>

#include "Commands/Session.h"
#include "Import/Flp.h"
#include "Playback/Nodes.h"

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

void writeProject(const File& file, const MemoryOutputStream& events) {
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

void fixture(const File& file, bool truncated, const MemoryOutputStream* directWave = nullptr) {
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
    if (directWave) {
        block(events, 213, *directWave);
    }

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
    writeProject(file, events);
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

Tree inlayPatch(Tree track) {
    auto slot = instrumentSlot(track);
    REQUIRE(slot["name"].toString() == "Inlay");
    auto* data = slot["state"].getBinaryData();
    REQUIRE(data);
    auto xml = AudioProcessor::getXmlFromBinary(data->getData(), (int) data->getSize());
    REQUIRE(xml);
    REQUIRE(xml->getChildByName("IComponent"));
    MemoryBlock bytes;
    REQUIRE(bytes.fromBase64Encoding(xml->getChildByName("IComponent")->getAllSubText()));
    auto patch = Tree::readFromData(bytes.getData(), bytes.getSize());
    REQUIRE(patch.hasType("Inlay"));
    return patch;
}

void registerInlay(Catalog& catalog) {
    PluginDescription type;
    type.name = "Inlay";
    type.manufacturerName = "Amaranth Audio Inc";
    type.pluginFormatName = "VST3";
    type.fileOrIdentifier = "/test/Inlay.vst3";
    type.isInstrument = true;
    catalog.plugins.addType(type);
}

TEST_CASE("FL sampler steps recover root and collected paths without choosing ambiguous files", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile cache(".xml"), source(".flp"), saved(".amr");
    Catalog catalog(cache.getFile());
    registerInlay(catalog);
    MemoryOutputStream events, notes;
    events.writeByte(66);
    events.writeShort(120);
    events.writeByte(65);
    events.writeShort(1);
    for (int ch = 0; ch < 3; ++ch) {
        notes.writeInt(ch * 24);
        notes.writeShort(0x4000);
        notes.writeShort((short) ch);
        notes.writeInt(0);
        notes.writeShort(60);
        notes.writeRepeatedByte(0, 7);
        notes.writeByte(111);
        notes.writeShort(0);
        events.writeByte(64);
        events.writeShort((short) ch);
        events.writeByte(21);
        events.writeByte(0);
        if (!ch) {
            events.writeByte((char) 135);
            events.writeInt(19);
        }
        MemoryOutputStream path;
        path.writeString("Z:\\Old\\Hit" + String(ch) + ".wav");
        block(events, 196, path);
    }
    block(events, 224, notes);
    writeProject(source.getFile(), events);
    const auto folder = source.getFile().withFileExtension(".samples");
    const auto file = folder.getChildFile("root-1/Hit0.wav");
    REQUIRE(file.getParentDirectory().createDirectory().wasOk());
    REQUIRE(file.create().wasOk());
    REQUIRE(folder.getChildFile("matches.json").replaceWithText(R"({"matches":[
        {"reference":"z:/old/hit0.wav","candidates":["root-1/Hit0.wav"]},
        {"reference":"Z:/Old/Hit1.wav","candidates":["a/Hit1.wav","b/Hit1.wav"]}]})"));
    Tree project, reopened;
    const auto result = Flp::importProject(source.getFile(), catalog, project, folder);
    REQUIRE(result["samples"].size() == 3);
    REQUIRE(result["samples"][0]["status"].toString() == "found");
    REQUIRE(result["samples"][1]["status"].toString().contains("ambiguous"));
    REQUIRE(result["samples"][2]["status"].toString() == "missing");
    REQUIRE(saveProject(project, saved.getFile(), {}).wasOk());
    REQUIRE(readProject(saved.getFile(), reopened).wasOk());
    auto first = reopened.getChild(1);
    auto zone = inlayPatch(first).getChild(0);
    REQUIRE(zone["file"].toString() == file.getFullPathName());
    REQUIRE((int) zone["root"] == 19);
    REQUIRE((int) zone["high"] == 127);
    REQUIRE((double) first.getChildWithName("clip")["notes"][0]["duration"] == .25);
    REQUIRE(inlayPatch(reopened.getChild(2)).getNumChildren() == 0);
    auto missing = inlayPatch(reopened.getChild(3)).getChild(0);
    REQUIRE((int) missing["root"] == 60);
    REQUIRE(missing["file"].toString().endsWith("Hit2.wav"));
    REQUIRE(folder.deleteRecursively());
}

TEST_CASE("DirectWave maps fixed and tagged zones to Inlay and rejects truncated maps", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile source(".flp"), cache(".xml");
    Catalog catalog(cache.getFile());
    registerInlay(catalog);
    const auto chunk = [](MemoryOutputStream& out, int tag, const MemoryOutputStream& body) {
        out.writeInt(tag);
        out.writeInt64((int64) body.getDataSize());
        out.write(body.getData(), body.getDataSize());
    };
    MemoryOutputStream state;
    int expectedZones = 1;
    SECTION("Fixed records") {
        state.writeInt(34);
        state.writeRepeatedByte(0, 10296 - 4);
        state.writeInt(1);
        state.writeRepeatedByte(0, 10444 + 32 - 10300);
        state.write("low.wav", 7);
        state.writeRepeatedByte(0, 260 - 7);
        const uint8 mapping[] = { 48, 46, 51, 0, 80 };
        state.write(mapping, 5);
        state.writeRepeatedByte(0, 1698 - 297);
    }
    SECTION("Tagged velocity layers") {
        expectedZones = 2;
        state.writeInt(38);
        state.writeRepeatedByte(0, 28);
        MemoryOutputStream program;
        for (bool soft : { false, true }) {
            MemoryOutputStream zone, keys, path;
            const uint8 mapping[] = { 48, 46, 51, (uint8) (soft ? 0 : 81), (uint8) (soft ? 80 : 127) };
            keys.write(mapping, 5);
            path.writeString(soft ? "low.wav" : "high.wav");
            chunk(zone, 500, keys);
            chunk(zone, 502, path);
            chunk(program, 3, zone);
        }
        chunk(state, 1, program);
    }
    SECTION("Truncated chunk") {
        state.writeInt(37);
        state.writeRepeatedByte(0, 28);
        state.writeInt(1);
        state.writeInt64(-1);
        expectedZones = 0;
    }
    fixture(source.getFile(), false, &state);
    Tree project;
    const auto report = Flp::importProject(source.getFile(), catalog, project);
    auto patch = inlayPatch(project.getChild(1));
    REQUIRE(patch.getNumChildren() == expectedZones);
    if (!expectedZones) {
        REQUIRE(report["report"].toString().contains("no usable sample map"));
        return;
    }
    const auto low = patch.getChild(0);
    REQUIRE(low["file"].toString().endsWith("low.wav"));
    REQUIRE((int) low["root"] == 48);
    REQUIRE((int) low["low"] == 46);
    REQUIRE((int) low["high"] == 51);
    REQUIRE((int) low["velocityMin"] == 1);
    REQUIRE((int) low["velocityMax"] == 80);
    if (expectedZones == 2) {
        REQUIRE((int) patch.getChild(1)["velocityMin"] == 81);
    }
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
        writeProject(source.getFile(), events);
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

TEST_CASE("FLP inverse Peak Controller links duck the Balance track using the source track", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile file(".flp"), cache(".xml"), output(".amr");
    Catalog catalog(cache.getFile());
    MemoryOutputStream events, link, formula;
    link.writeShort((short) 0x8001);
    link.writeShort(0x20c3); // Insert 3, slot 3.
    link.writeInt(0);
    link.writeShort((short) 0x8001);
    link.writeShort(0x2084); // Insert 2, slot 4.
    link.writeInt(8);
    link.writeInt(469);
    block(events, 227, link);
    String expression = "1 - Input";
    auto project = newProject();
    Tree detector("track", { { "id", "kick" }, { "name", "Kick" } });
    Tree target("track", { { "id", "pad" }, { "name", "Pad" } });
    project.appendChild(detector, nullptr);
    project.appendChild(target, nullptr);
    std::map<int, Tree> tracks { { 0, detector }, { 1, target } };
    bool expectDuck = false;
    bool bypass = false;
    String destination = "Fruity Balance";
    SECTION("inverted volume") { expectDuck = true; }
    SECTION("scaled inverted volume") {
        expression = "0.8*(1-Input)";
        expectDuck = true;
    }
    SECTION("positive modulation") { expression = "Input"; }
    SECTION("unrelated formula") {
        events.writeByte(66);
        events.writeShort(120);
    }
    SECTION("multiple linked sources") {
        MemoryOutputStream first;
        first.writeString(expression);
        block(events, 230, first);
        link.setPosition(2);
        link.writeShort(0x20c2);
        block(events, 227, link);
    }
    SECTION("bypassed detector") { bypass = true; }
    SECTION("ambiguous detector") {
        Tree extra("track", { { "id", "snare" }, { "name", "Snare" } });
        project.appendChild(extra, nullptr);
        tracks.emplace(2, extra);
    }
    SECTION("another effect") { destination = "Fruity Filter"; }
    formula.writeString(expression);
    block(events, 230, formula);
    writeProject(file.getFile(), events);
    auto song = Flp::read(file.getFile());
    song.rack[0].insert = 3;
    song.rack[1].insert = 2;
    song.effects = { { 3, 3, "Fruity Peak Controller" }, { 2, 4, destination } };
    if (bypass) {
        song.bypassed.emplace(3, 3);
    }
    if (tracks.size() > 2) {
        song.rack[2].insert = 3;
    }
    Flp::installPlugins(song, catalog, tracks, project);
    REQUIRE(saveProject(project, output.getFile(), {}).wasOk());
    Tree saved;
    REQUIRE(readProject(output.getFile(), saved).wasOk());
    REQUIRE(effectSlots(find(saved, "kick")).empty());
    const auto slots = effectSlots(find(saved, "pad"));
    if (expectDuck) {
        REQUIRE(slots.size() == 1);
        REQUIRE(slots.front()["connection"].toString() == "duck");
        REQUIRE(slots.front()["peerId"].toString() == "kick");
    } else {
        REQUIRE(slots.empty());
    }
}

TEST_CASE("FL slide markers bend held voices by colour and carry through trims and recall", "[daw][flp]") {
    ScopedJuceInitialiser_GUI init;
    TemporaryFile source(".flp"), cache(".xml"), saved(".amr");
    Catalog catalog(cache.getFile());
    MemoryOutputStream events, notes, playlist;
    events.writeByte(66);
    events.writeShort(120);
    events.writeByte(65);
    events.writeShort(1);
    const auto note = [&](int tick, int length, int key, int colour, bool slide) {
        notes.writeInt(tick);
        notes.writeShort(slide ? 0x4008 : 0x4000);
        notes.writeShort(2);
        notes.writeInt(length);
        notes.writeShort((short) key);
        notes.writeShort(0);
        notes.writeByte(120);
        notes.writeShort(0);
        notes.writeByte((char) colour);
        notes.writeByte(64);
        notes.writeByte(slide ? 0 : 90);
        notes.writeShort(0);
    };
    note(48, 48, 61, 4, true);
    note(0, 192, 72, 0, false);
    note(0, 192, 64, 4, false);
    note(0, 192, 60, 4, false);
    note(144, 96, 63, 4, true);
    note(192, 48, 65, 4, true);
    block(events, 224, notes);
    for (int start : { 0, 192, 384 }) {
        playlist.writeInt(start);
        playlist.writeShort(20480);
        playlist.writeShort(20481);
        playlist.writeInt(start == 384 ? 48 : 192);
        playlist.writeRepeatedByte(0, 12);
        playlist.writeInt(start == 384 ? 72 : -1);
        playlist.writeInt(-1);
    }
    block(events, 233, playlist);
    writeProject(source.getFile(), events);
    Tree project, reopened;
    const auto result = Flp::importProject(source.getFile(), catalog, project);
    REQUIRE(result["report"].toString().contains("no held note"));
    REQUIRE(saveProject(project, saved.getFile(), {}).wasOk());
    REQUIRE(readProject(saved.getFile(), reopened).wasOk());
    auto track = reopened.getChild(1);
    const auto first = track.getChild(0);
    REQUIRE(first.hasProperty("patternId"));
    REQUIRE(first["patternId"] == track.getChild(1)["patternId"]);
    const auto full = phrase(first, 120.);
    REQUIRE(full.notes.size() == 3);
    REQUIRE_FALSE(full.notes[0].expression.hasExpression());
    const auto& curve = full.notes[1].expression;
    REQUIRE(curve.range == 12);
    REQUIRE(curve == full.notes[2].expression);
    REQUIRE(curve.pitchAt(.25f) == 0.f);
    REQUIRE(curve.pitchAt(.375f) == -1.5f);
    REQUIRE(curve.pitchAt(.625f) == -3.f);
    REQUIRE(curve.pitchAt(1.f) == -2.f);
    const auto trimmed = phrase(track.getChild(2), 120.);
    const auto& excerpt = trimmed.notes.at(1).expression;
    REQUIRE(excerpt.pitchAt(excerpt.source(0.f)) == -1.5f);
    REQUIRE(excerpt.pitchAt(excerpt.source(1.f)) == -3.f);

    SequenceNode::Schedule schedule(SequenceNode::prepare(track, 120., 48000.));
    size_t index = 0;
    const auto held = schedule.before(30000, index);
    REQUIRE(held.notes[72] == 90);
    REQUIRE(held.voices[1].wheel == 6144);
    REQUIRE(held.voices[2].wheel == 6144);
}

TEST_CASE("An interrupted FL slide starts at the in-flight pitch", "[daw][flp]") {
    Flp::Song song;
    auto& notes = song.patterns[1].lanes[{ 2, -1 }];
    notes = { { 0, 192, 60, 90 }, { 48, 96, 64, 90, 0, true }, { 96, 48, 59, 90, 0, true } };
    Flp::resolveSlides(song);
    REQUIRE(notes.size() == 1);
    REQUIRE(notes.front().pitch.pitchAt(.5f) == 2.f);
    REQUIRE(notes.front().pitch.pitchAt(.75f) == -1.f);
    REQUIRE(notes.front().pitch.pitchAt(1.f) == -1.f);
}

TEST_CASE("Imported Sytrus racks reserve one identical patch per overlapping wheel", "[daw][flp]") {
    Flp::Song song;
    song.ppq = 96;
    song.versionText = MemoryBlock("10.0", 5);
    Flp::Channel channel;
    channel.state = MemoryBlock("Patch", 5);
    channel.sytrusWrapper = MemoryBlock("Wrapper", 7);
    channel.pitchRange = 12;
    for (int voices : { 0, 2 }) {
        channel.pitchVoices = voices;
        const auto bytes = Flp::sytrusProject(song, channel);
        TemporaryFile source(".flp");
        REQUIRE(source.getFile().replaceWithData(bytes.getData(), bytes.getSize()));
        const auto rack = Flp::read(source.getFile());
        REQUIRE(rack.patterns.empty());
        REQUIRE(rack.playlist.empty());
        REQUIRE(rack.rack.size() == (size_t) voices + 1);
        for (int i = 0; i <= voices; ++i) {
            const auto& copy = rack.rack.at(i);
            REQUIRE(copy.generator == "Sytrus");
            REQUIRE(copy.state == channel.state);
            REQUIRE(copy.sytrusWrapper == channel.sytrusWrapper);
        }
    }
}

TEST_CASE("Edited Sytrus notes use linked wheels and overflow through ordinary gates", "[daw][flp][expression]") {
    Flp::Song song;
    song.ppq = 96;
    song.versionText = MemoryBlock("21.0", 5);
    song.unicode = true;
    Flp::Channel channel;
    channel.state = MemoryBlock("Patch", 5);
    channel.sytrusWrapper = MemoryBlock("Wrapper", 7);
    channel.pitchRange = 12;
    Tree track("track", { { "channel", 1 } });
    Tree clip("clip", { { "id", "phrase" }, { "startBeat", 0. }, { "lengthBeats", 4. } });
    track.appendChild(clip, nullptr);
    Phrase phrase;
    phrase.notes = { { 50, 80, 0., 2. }, { 64, 90, 0., 1. }, { 67, 95, .25, .5 }, { 72, 70, 1., .5 } };
    phrase.notes[0].expression.points = { { 0.f, 0.f }, { 1.f, 0.f } };
    for (int i : { 1, 2, 3 }) {
        phrase.notes[i].expression.points = { { 0.f, 1.f }, { 1.f, 1.f } };
    }
    phrase.notes[0].eventId = "flat";
    phrase.notes[1].eventId = "first";
    phrase.notes[2].eventId = "overlap";
    phrase.notes[3].eventId = "later";
    clip.setProperty("notes", events(phrase)["notes"], nullptr);
    SequenceNode::ClipCache cache;
    auto prepare = [&](int members) {
        channel.pitchVoices = members;
        const auto data = Flp::sytrusProject(song, channel);
        const auto routing = Flp::sytrusChannels({ static_cast<const uint8*>(data.getData()), data.getSize() });
        return SequenceNode::Schedule(SequenceNode::prepare(track, 120., 48000., &cache, false, routing));
    };
    size_t index = 0;
    const auto plain = prepare(0).before(24000, index);
    REQUIRE(plain.notes[64] == 90);
    REQUIRE(plain.notes[67] == 95);

    const auto edited = prepare(1);
    const auto& routes = cache.at("phrase").expressionChannels;
    REQUIRE(routes.count("flat") == 0);
    REQUIRE(routes.at("first") == 2);
    REQUIRE(routes.at("overlap") == 1);
    REQUIRE(routes.at("later") == 2);
    const auto overlap = edited.before(24000, index);
    REQUIRE(overlap.notes[50] == 80);
    REQUIRE(overlap.voices[1].pitch == 64);
    REQUIRE(overlap.voices[1].wheel == 8875);
    REQUIRE(overlap.notes[67] == 95);
    REQUIRE(overlap.voices[2].velocity == 0);
    REQUIRE(edited.before(48001, index).voices[1].pitch == 72);
    REQUIRE(edited.before(73000, index).voices[1].wheel == 8192);
    REQUIRE(readExpression(clip["notes"][2]["expression"]) == phrase.notes[2].expression);

    const auto independent = prepare(2).before(24000, index);
    REQUIRE(cache.at("phrase").expressionChannels.at("overlap") == 3);
    REQUIRE(independent.voices[2].pitch == 67);
    REQUIRE(independent.voices[2].wheel == 8875);
    REQUIRE(independent.notes[67] == 0);

    phrase.notes[2].pitch = 50;
    clip.setProperty("notes", events(phrase)["notes"], nullptr);
    const auto sameKey = prepare(1);
    REQUIRE(sameKey.before(40000, index).notes[50] > 0);
    REQUIRE(sameKey.before(96001, index).notes[50] == 0);

    auto repeat = clip.createCopy();
    repeat.setProperty("id", "repeat", nullptr);
    track.appendChild(repeat, nullptr);
    prepare(1);
    REQUIRE(cache.at("phrase").expressionChannels.at("first") == 2);
    REQUIRE(cache.at("repeat").expressionChannels.at("first") == 1);
    repeat.setProperty("startBeat", 4., nullptr);
    prepare(1);
    REQUIRE(cache.at("repeat").expressionChannels.at("first") == 2);
}

}
