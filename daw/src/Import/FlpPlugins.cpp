#include "Hosting/Catalog.h"
#include "Hosting/PluginHosting.h"
#include "Import/Flp.h"
#include "Project/Connection.h"

namespace Daw::Flp {

using namespace juce;

String replacement(const String& name) {
    static const std::map<String, String> matches {
        { "fruity parametric eq", "Equalizer" }, { "fruity parametric eq 2", "Equalizer" },
        { "fruity 7 band eq", "Equalizer" }, { "equo", "Equalizer" },
        { "fruity delay", "Delay" }, { "fruity delay 2", "Delay" },
        { "fruity delay 3", "Delay" }, { "fruity delay bank", "Delay" },
        { "fruity chorus", "Chorus" }, { "fruity flangus", "Chorus" },
        { "fruity stereo enhancer", "Chorus" },
        { "fruity reeverb", "Reverb" }, { "fruity reeverb 2", "Reverb" },
        { "fruity convolver", "Reverb" },
        { "fruity blood overdrive", "Distortion" }, { "fruity fast dist", "Distortion" },
        { "fruity waveshaper", "Distortion" }, { "fruity soft clipper", "Distortion" },
        { "fruity limiter", "Maximizer" }, { "fruity compressor", "Maximizer" },
        { "fruity multiband compressor", "Maximizer" }, { "maximus", "Maximizer" },
        { "soundgoodizer", "Maximizer" }
    };
    const auto match = matches.find(name.trim().toLowerCase());
    return match == matches.end() ? String() : match->second;
}

static MemoryBlock cycleDocument(const MemoryBlock& state) {
    const auto* data = static_cast<const uint8*>(state.getData());
    // Fruity Wrapper uses a 13 or 21 byte prefix before the old Cycle settings.
    for (size_t offset : { 13u, 21u }) {
        if (state.getSize() < offset + 12 || ByteOrder::littleEndianInt(data + offset) != 0x0ddca5e5
                || memcmp(data + offset + 8, "VC2!", 4)) {
            continue;
        }
        const auto start = offset + 8 + ByteOrder::littleEndianInt(data + offset + 4);
        if (start + 1024 < state.getSize() && ByteOrder::littleEndianInt(data + start) == 0xc0dedbad) {
            return MemoryBlock(data + start, state.getSize() - start);
        }
    }
    return {};
}

MemoryBlock unwrapPlugin(const MemoryBlock& wrapper, String& name) {
    if (wrapper.getSize() < 4) {
        return {};
    }
    MemoryInputStream stream(wrapper, false);
    stream.skipNextBytes(4);
    MemoryBlock state;
    while (stream.getNumBytesRemaining() >= 12) {
        const auto key = stream.readInt();
        const auto size = stream.readInt64();
        if (size < 0 || size > stream.getNumBytesRemaining()) {
            return {};
        }
        if (key == 53) {
            stream.readIntoMemoryBlock(state, (int) size);
        } else if (key == 54 && size < 1024) {
            MemoryBlock field;
            stream.readIntoMemoryBlock(field, (int) size);
            name = String::createStringFromData(field.getData(), (int) size);
        } else {
            stream.skipNextBytes(size);
        }
    }
    if (!name.equalsIgnoreCase("Cycle") && !name.equalsIgnoreCase("CycleD") && !name.equalsIgnoreCase("Cycle64")) {
        return {};
    }
    name = "Cycle";
    const auto document = cycleDocument(state);
    if (document.isEmpty()) {
        return {};
    }

    // Cycle reads the document through its legacy migrator. Never apply
    // another machine's global settings, paths or interface preferences.
    MemoryBlock settings;
    AudioProcessor::copyXmlToBinary(XmlElement("PluginSettings"), settings);
    MemoryOutputStream component;
    component.writeInt((int) 0xc0dedbad);
    component.writeInt((int) settings.getSize());
    component.write(settings.getData(), settings.getSize());
    component.write(document.getData(), document.getSize());
    return vst3State(component.getMemoryBlock());
}

MemoryBlock vst3State(const MemoryBlock& component) {
    XmlElement xml("VST3PluginState");
    xml.createNewChildElement("IComponent")->addTextElement(component.toBase64Encoding());
    MemoryBlock result;
    AudioProcessor::copyXmlToBinary(xml, result);
    return result;
}

static void attach(Tree track, const PluginDescription& type, const MemoryBlock& state = {}) {
    Tree slot(type.isInstrument ? "instrument" : "effect", { { "id", Uuid().toString() } });
    Catalog::link(slot, type, nullptr);
    if (state.getSize()) {
        slot.setProperty("state", state, nullptr);
    }
    track.addChild(slot, type.isInstrument ? 0 : -1, nullptr);
}

using Routes = std::map<int, std::vector<Tree>>;

static bool bypassed(const Song& song, MixerSlot slot) {
    return song.bypassed.count({ slot.first, -1 }) || song.bypassed.count(slot);
}

static bool addDucker(Tree target, Tree detector) {
    if (target == detector || effectSlots(target).size() >= effectSlotCount) {
        return false;
    }
    UndoManager edits;
    const auto command = object({ { "connection", "duck" }, { "peerId", detector["id"] } });
    if (Connection::edit(target, {}, Uuid().toString(), command, edits).failed()
            || Connection::validate(target.getParent()).failed()) {
        edits.undo();
        return false;
    }
    return true;
}

static bool mapDucking(Song& song, const Effect& effect, const Routes& routes,
        const std::set<MixerSlot>& peaks) {
    const auto link = song.duckSources.find({ effect.insert, effect.slot });
    if (link == song.duckSources.end() || !effect.name.equalsIgnoreCase("Fruity Balance")) {
        return false;
    }
    if (link->second.size() != 1) {
        song.warnings.add("Balance " + String(effect.insert) + " - multiple controller sources, skipped Ducker");
        return true;
    }
    const auto source = *link->second.begin();
    if (!peaks.count(source)) {
        return false;
    }
    const auto from = routes.find(source.first);
    const auto to = routes.find(effect.insert);
    const String label = "Peak Controller " + String(source.first) + " -> Balance " + String(effect.insert);
    if (bypassed(song, source) || !source.first || !effect.insert || from == routes.end()
            || from->second.size() != 1 || to == routes.end()) {
        song.warnings.add(label + " - Ducker needs active, direct routing and one source");
        return true;
    }
    for (auto target : to->second) {
        const auto detector = from->second.front();
        if (addDucker(target, detector)) {
            song.warnings.add(label + " - Ducker on " + target["name"].toString()
                    + " triggered by " + detector["name"].toString());
        } else {
            song.warnings.add(label + " - Ducker skipped, check routing or rack space");
        }
    }
    return true;
}

void installPlugins(Song& song, Catalog& catalog, const std::map<int, Tree>& tracks, Tree project) {
    std::map<String, PluginDescription> available;
    for (const auto& entry : catalog.choices()) {
        const auto& type = entry.type;
        if (type.pluginFormatName == "VST3" && (type.manufacturerName == "Amaranth"
                || type.manufacturerName == "Amaranth Audio Inc")) {
            available.emplace(type.name.fromLastOccurrenceOf("Amaranth ", false, false), type);
        }
        if (type.fileOrIdentifier == flIdentifier && hostingRule(type, hostingSettingsFile()).flApplication != File()) {
            available.emplace("Sytrus", type);
        }
    }

    Routes destinations;
    destinations[0].push_back(find(project, "master"));
    for (const auto& [index, track] : tracks) {
        const auto& channel = song.rack.at(index);
        if (channel.insert > 0) {
            destinations[channel.insert].push_back(track);
        }
        const auto type = available.find(channel.generator);
        if (type != available.end() && type->second.isInstrument && channel.state.getSize()) {
            if (channel.sytrusWrapper.getSize()) {
                attach(track, type->second, sytrusProject(song, channel));
            } else {
                attach(track, type->second, channel.state);
            }
        } else {
            auto missing = channel.generator == "Inlay" ? String("sampler (scan Inlay VST3)")
                    : channel.sample.isNotEmpty() ? channel.sample : channel.generator;
            song.warnings.add(track["name"].toString() + " - unassigned " + missing);
        }
    }

    std::set<MixerSlot> peaks;
    for (const auto& fx : song.effects) {
        if (fx.name.equalsIgnoreCase("Fruity Peak Controller")) {
            peaks.emplace(fx.insert, fx.slot);
        }
    }
    for (const auto& fx : song.effects) {
        String source = "Insert " + String(fx.insert) + " / " + fx.name;
        if (bypassed(song, { fx.insert, fx.slot })) {
            song.warnings.add(source + " - bypassed");
            continue;
        }
        if (peaks.count({ fx.insert, fx.slot })) {
            song.warnings.add(source + " - only inverse Balance links can drive Ducker");
            continue;
        }
        if (mapDucking(song, fx, destinations, peaks)) {
            continue;
        }
        const auto name = replacement(fx.name);
        auto target = available.find(name);
        if (name.isEmpty() || target == available.end() || target->second.isInstrument) {
            song.warnings.add(source + (name.isEmpty() ? " - unmapped" : " - scan Amaranth " + name));
        } else if (!destinations.count(fx.insert)) {
            song.warnings.add(source + " - no direct route");
        } else {
            for (auto track : destinations.at(fx.insert)) {
                if (effectSlots(track).size() >= effectSlotCount) {
                    song.warnings.add(source + " - insert rack full");
                } else {
                    attach(track, target->second);
                    song.warnings.add(source + " -> " + name + " on " + track["name"].toString());
                }
            }
        }
    }
}

}
