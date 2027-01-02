#include "Import/Flp.h"
#include "../../../inlay/Patch.h"

namespace Daw::Flp {

using namespace juce;

namespace {

using Bytes = Span<const uint8>;

struct Zone {
    String path;
    int root;
    int low;
    int high;
    Range<int> velocities;
};

bool addZone(std::vector<Zone>& zones, Bytes keys, Bytes name) {
    if (keys.size() < 5 || name.empty() || name.size() > 4096 || zones.size() >= 512
            || keys[1] > keys[0] || keys[0] > keys[2] || keys[2] > 127
            || keys[3] > keys[4] || !keys[4] || keys[4] > 127) {
        return false;
    }
    const auto path = String::createStringFromData(name.data(), (int) name.size());
    if (path.isEmpty()) {
        return false;
    }
    zones.push_back({ path, keys[0], keys[1], keys[2], { jmax(1, (int) keys[3]), keys[4] + 1 } });
    return true;
}

// DirectWave 32/34 stores 128 program headers, each followed by fixed-size zone records.
bool legacyProgram(Bytes data, std::vector<Zone>& zones) {
    constexpr size_t header = 452;
    constexpr size_t stride = 1698;
    size_t offset = 9992;
    while (offset + header <= data.size()) {
        const auto count = ByteOrder::littleEndianInt(data.data() + offset + 304);
        offset += header;
        if (!count) {
            continue;
        }
        if (count > 512 || count > (data.size() - offset) / stride) {
            return false;
        }
        for (size_t i = 0; i < count; ++i) {
            const auto* record = data.data() + offset + i * stride;
            if (!addZone(zones, { record + 292, 5 }, { record + 32, 260 })) {
                return false;
            }
        }
        return true;
    }
    return false;
}

// Newer programs, zones and fields each have a 32-bit tag and 64-bit payload length.
template <typename Visitor>
bool chunks(Bytes data, Visitor visit) {
    while (!data.empty()) {
        if (data.size() < 12) {
            return false;
        }
        const auto tag = ByteOrder::littleEndianInt(data.data());
        const auto size = ByteOrder::littleEndianInt64(data.data() + 4);
        if (size > data.size() - 12 || !visit(tag, Bytes(data.data() + 12, (size_t) size))) {
            return false;
        }
        data = Bytes(data.data() + 12 + size, data.size() - 12 - size);
    }
    return true;
}

bool directWave(const MemoryBlock& state, std::vector<Zone>& zones) {
    Bytes data(static_cast<const uint8*>(state.getData()), state.getSize());
    if (data.size() < 32) {
        return false;
    }
    const auto layout = ByteOrder::littleEndianInt(data.data());
    if (layout == 32 || layout == 34) {
        return legacyProgram(data, zones);
    }
    if (layout < 36 || layout > 38) {
        return false;
    }
    return chunks({ data.data() + 32, data.size() - 32 }, [&](uint32 tag, Bytes program) {
        if (tag != 1 || !zones.empty()) {
            return true;
        }
        return chunks(program, [&](uint32 type, Bytes zone) {
            if (type != 3) {
                return true;
            }
            Bytes keys;
            Bytes path;
            return chunks(zone, [&](uint32 field, Bytes value) {
                if (field == 500) {
                    keys = value;
                } else if (field == 502) {
                    path = value;
                }
                return true;
            }) && addZone(zones, keys, path);
        });
    }) && !zones.empty();
}

String normalise(const String& path) {
    return path.replaceCharacter('\\', '/');
}

class Samples {
public:
    Samples(const File& project, const File& folder) :
            base(project)
        ,   samples(folder == File() ? base.getChildFile("Samples") : folder) {}

    File resolve(const String& reference) {
        const auto path = normalise(reference);
        const auto name = path.fromLastOccurrenceOf("/", false, false);
        if (name.isEmpty() || name == "." || name == ".." || File::isAbsolutePath(name)) {
            return {};
        }
        if (!path.startsWith("//") && !path.startsWithChar('~') && !reference.startsWithChar('\\')) {
            if (File::isAbsolutePath(path)) {
                if (File(path).existsAsFile()) {
                    return File(path);
                }
            } else if (!path.containsChar(':') && !path.startsWithChar('%')) {
                const auto local = base.getChildFile(path);
                if (local.isAChildOf(base) && local.existsAsFile()) {
                    return local;
                }
            }
        }
        if (!loaded) {
            loadMatches();
        }
        if (auto match = collected.find(path.toLowerCase()); match != collected.end()) {
            return match->second;
        }
        const auto sibling = base.getChildFile(name);
        return sibling.existsAsFile() ? sibling : samples.getChildFile(name);
    }

private:
    void loadMatches() {
        loaded = true;
        const auto manifest = samples.getChildFile("matches.json");
        if (!manifest.existsAsFile() || manifest.getSize() > 16 * 1024 * 1024) {
            return;
        }
        const auto data = JSON::parse(manifest);
        const auto* matches = data["matches"].getArray();
        if (!matches) {
            return;
        }
        for (const auto& match : *matches) {
            const auto& candidates = match["candidates"];
            const auto path = normalise(match["reference"].toString()).toLowerCase();
            if (candidates.size() > 1) {
                collected[path] = File();
            } else if (candidates.size() == 1) {
                const auto relative = normalise(candidates[0].toString());
                if (relative.isEmpty() || File::isAbsolutePath(relative) || relative.containsChar(':')
                        || StringArray::fromTokens(relative, "/", "").contains("..")) {
                    continue;
                }
                const auto file = samples.getChildFile(relative);
                if (file.isAChildOf(samples) && file.getFileName().equalsIgnoreCase(path.fromLastOccurrenceOf("/", false, false))) {
                    collected[path] = file;
                }
            }
        }
    }

    File base;
    File samples;
    bool loaded = false;
    std::map<String, File> collected;
};

std::vector<Zone> sampleMap(const Channel& channel, const String& label, StringArray& warnings) {
    if (!channel.generator.equalsIgnoreCase("DirectWave")) {
        if (channel.sample.isEmpty()) {
            return {};
        }
        return { { channel.sample, channel.root, 0, 127, { 1, 128 } } };
    }
    std::vector<Zone> zones;
    if (!directWave(channel.directWave, zones)) {
        return {};
    }
    std::stable_sort(zones.begin(), zones.end(), [](const Zone& a, const Zone& b) {
        return std::make_pair(a.root, a.velocities.getStart()) < std::make_pair(b.root, b.velocities.getStart());
    });
    // Inlay's editor shares key boundaries across layers and requires ordered velocity splits.
    std::vector<Zone> layers;
    for (auto& zone : zones) {
        if (!layers.empty()) {
            const auto& last = layers.back();
            const bool conflict = last.root == zone.root
                    ? last.low != zone.low || last.high != zone.high || last.velocities.intersects(zone.velocities)
                    : last.high >= zone.low;
            if (conflict) {
                warnings.addIfNotAlreadyThere(label + " - skipped overlapping DirectWave layers");
                continue;
            }
        }
        layers.push_back(std::move(zone));
    }
    return layers;
}

}

var prepareSamples(Song& song, const std::map<int, Tree>& tracks, const File& projectFolder,
        const File& sampleFolder) {
    Samples files(projectFolder, sampleFolder);
    Array<var> references;
    for (const auto& [index, track] : tracks) {
        auto& channel = song.rack.at(index);
        const bool multi = channel.generator.equalsIgnoreCase("DirectWave");
        const bool sampler = channel.generator.equalsIgnoreCase("Sampler") || (channel.generator.isEmpty()
                && (channel.kind == 0 || channel.sample.isNotEmpty()));
        if (!multi && !sampler) {
            continue;
        }
        const String name = track["name"];
        const String source = multi ? "DirectWave" : "Sampler";
        const String label = name == source ? name : name + " (" + source + ")";
        const auto zones = sampleMap(channel, label, song.warnings);
        auto patch = Inlay::patchState(track["name"]);
        patch.setProperty("Attack", 0.f, nullptr);
        patch.setProperty("Sustain", 1.f, nullptr);
        patch.setProperty("Cycles", 0.f, nullptr);
        int missing = 0;
        for (const auto& zone : zones) {
            const auto file = files.resolve(zone.path);
            const bool found = file.existsAsFile();
            const String status = file == File() ? "ambiguous or invalid" : found ? "found" : "missing";
            references.add(object({ { "trackId", track["id"] }, { "reference", zone.path },
                    { "path", file.getFullPathName() }, { "status", status }, { "root", zone.root } }));
            if (!found) {
                if (missing == 0) {
                    song.warnings.add(label + " - " + status + " " + zone.path);
                }
                ++missing;
            }
            if (file == File()) {
                continue;
            }
            patch.appendChild(Inlay::zoneState(file, zone.root, zone.low, zone.high, zone.velocities), nullptr);
        }
        if (zones.empty()) {
            song.warnings.add(label + " - no usable sample map");
        } else {
            song.warnings.add(label + " - " + String(patch.getNumChildren()) + " Inlay zones, "
                    + String(missing) + " unresolved samples");
        }
        MemoryOutputStream component;
        patch.writeToStream(component);
        channel.generator = "Inlay";
        channel.state = vst3State(component.getMemoryBlock());
    }
    return references;
}

}
