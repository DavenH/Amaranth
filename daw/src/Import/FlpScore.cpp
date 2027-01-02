#include "Import/Flp.h"
#include "Project/AutomationFit.h"

namespace Daw::Flp {

using namespace juce;

namespace {

struct Region {
    int pattern;
    int64 start, end;
    std::vector<Event> events;
};

using Regions = std::map<Lane, std::vector<Region>>;

Regions arrange(Song& song, const std::vector<Placement>& playlist) {
    Regions result;
    size_t remaining = 250000;
    size_t remainingPoints = 1000000;
    for (const auto& item : playlist) {
        const auto pattern = song.patterns.find(item.pattern);
        if (pattern == song.patterns.end() || !item.length) {
            song.warnings.addIfNotAlreadyThere("Skipped missing or empty patterns");
            continue;
        }
        for (const auto& [lane, events] : pattern->second.lanes) {
            if (events.size() > remaining) {
                throw String("FLP exceeds the 250,000 event arrangement limit");
            }
            remaining -= events.size();
            Region region { item.offset ? 0 : item.pattern, item.start, item.start + item.length, {} };
            for (const auto& source : events) {
                if (source.pitch.points.size() > remainingPoints) {
                    throw String("Too many arranged FL Studio slide points");
                }
                remainingPoints -= source.pitch.points.size();
                auto event = source;
                event.tick -= item.offset;
                if (event.tick >= item.length || (event.tick < 0 && event.tick + event.length <= 0)) {
                    continue;
                }
                if (!event.pitch.empty()) {
                    auto& shape = event.pitch;
                    shape.start = (float) (jmax(int64(0), -event.tick) / (double) event.length);
                    shape.end = (float) (jmin(event.length, item.length - event.tick) / (double) event.length);
                    if (shape.start >= shape.end) {
                        shape = {};
                    }
                }
                if (event.tick < 0) {
                    event.length += event.tick;
                    event.tick = 0;
                }
                event.length = jmin(event.length, item.length - event.tick);
                region.events.push_back(std::move(event));
            }
            if (!region.events.empty()) {
                result[lane].push_back(std::move(region));
            }
        }
    }
    return result;
}

Regions arrangement(Song& song) {
    auto regions = arrange(song, song.playlist);
    if (!regions.empty()) {
        return regions;
    }

    // FL saves the current pattern separately even in files with an empty
    // placeholder playlist. Do not invent a sequence of unplaced patterns.
    auto current = song.patterns.find(song.selected);
    if (current == song.patterns.end() || current->second.lanes.empty()) {
        current = std::find_if(song.patterns.begin(), song.patterns.end(), [](const auto& entry) {
            return !entry.second.lanes.empty();
        });
        if (current == song.patterns.end()) {
            return {};
        }
    }
    int64 end = 0;
    for (const auto& [lane, events] : current->second.lanes) {
        for (const auto& event : events) {
            end = jmax(end, event.tick + jmax<int64>(1, event.length));
        }
    }
    song.warnings.add("No playable playlist. Imported pattern " + String(current->first));
    return arrange(song, { { current->first, 0, end, 0 } });
}

void mergeOverlaps(std::vector<Region>& regions) {
    std::stable_sort(regions.begin(), regions.end(), [](const Region& a, const Region& b) {
        return a.start < b.start;
    });
    size_t last = 0;
    for (size_t i = 1; i < regions.size(); ++i) {
        auto& a = regions[last];
        auto& b = regions[i];
        if (a.end <= b.start) {
            ++last;
            if (last != i) {
                regions[last] = std::move(b);
            }
            continue;
        }
        for (auto& event : b.events) {
            event.tick += b.start - a.start;
            a.events.push_back(std::move(event));
        }
        a.end = jmax(a.end, b.end);
        a.pattern = 0;
    }
    regions.resize(last + 1);
}

var notes(const Region& region, double ppq, int range) {
    Array<var> values;
    for (const auto& e : region.events) {
        auto note = object({ { "beat", e.tick / ppq }, { "duration", e.length / ppq },
                { "pitch", e.key }, { "velocity", e.value } });
        if (!e.pitch.empty()) {
            Amaranth::NoteExpression shape { e.pitch };
            shape.range = range;
            note.getDynamicObject()->setProperty("expression", writeExpression(shape));
        }
        values.add(std::move(note));
    }
    return identifyEvents(values);
}

var controls(const Region& region, double ppq, int controller) {
    Array<var> values;
    AutomationFit::Points points;
    for (const auto& e : region.events) {
        points.push_back({ e.tick / ppq, e.value, values.size(), true, {} });
        values.add(object({ { "beat", e.tick / ppq }, { "value", e.value }, { "controller", controller } }));
    }
    if (points.size() < 8) {
        return identifyEvents(values);
    }
    // Continuous deviation from the source polyline, below 2% of full scale.
    const auto fit = AutomationFit::simplify(points, 2.5);
    return identifyEvents(AutomationFit::replace(values, points, fit));
}

Tree makeClip(Song& song, Region& region, int controller, int range) {
    std::stable_sort(region.events.begin(), region.events.end(), [](const Event& a, const Event& b) {
        return a.tick < b.tick;
    });
    const double ppq = song.ppq;
    const double start = region.start / ppq;
    const double length = (region.end - region.start) / ppq;
    if (controller >= 0) {
        auto clip = automationClip(controller, start, length);
        clip.setProperty("cc", controls(region, ppq, controller), nullptr);
        return clip;
    }
    String name = "Pattern excerpt";
    if (region.pattern) {
        name = song.patterns.at(region.pattern).name;
        if (name.isEmpty()) {
            name = "Pattern " + String(region.pattern);
        }
    }
    return Tree("clip", { { "id", Uuid().toString() }, { "name", name }, { "startBeat", start },
            { "lengthBeats", length }, { "notes", notes(region, ppq, range) } });
}

Tree makeTrack(const Channel& ch, int index) {
    String label = ch.name.isEmpty() ? ch.generator : ch.name;
    if (label.isEmpty()) {
        label = "Sampler " + String(index + 1);
    }
    return Tree("track", { { "id", Uuid().toString() }, { "name", label },
            { "channel", 1 }, { "mute", !ch.enabled }, { "gain", -12. } });
}

void preparePitch(Channel& channel, const std::vector<Region>& parts, StringArray& report, String name) {
    std::map<int64, int> changes;
    int bent = 0;
    for (const auto& part : parts) {
        for (const auto& event : part.events) {
            if (!event.pitch.empty()) {
                channel.pitchRange = jmax(channel.pitchRange, event.pitch.range);
                ++changes[part.start + event.tick];
                --changes[part.start + event.tick + event.length];
                ++bent;
            }
        }
    }
    if (!bent) {
        return;
    }
    int active = 0;
    for (const auto& [tick, change] : changes) {
        active += change;
        channel.pitchVoices = jmax(channel.pitchVoices, active);
    }
    if (channel.pitchVoices > 15) {
        channel.pitchVoices = 15;
        report.add(name + " - more than 15 simultaneous slides, extra voices play at base pitch");
    }
    report.add(name + " - " + String(bent) + " notes with slide pitch curves, wheel range +/-"
            + String(channel.pitchRange));
}

void placeClips(Tree track, Song& song, Lane lane, std::vector<Region>& parts) {
    auto& channel = song.rack.at(lane.first);
    if (lane.second == -1) {
        preparePitch(channel, parts, song.warnings, track["name"].toString());
        // Leave room for a later pitch edit, including on tracks that
        // had no slide markers when the rack was built.
        if (channel.sytrusWrapper.getSize() && channel.pitchVoices < 15) {
            ++channel.pitchVoices;
        }
    }
    mergeOverlaps(parts);
    std::map<std::pair<int, int64>, Tree> originals;
    for (auto& part : parts) {
        auto& original = originals[{ part.pattern, part.end - part.start }];
        Tree clip;
        if (part.pattern && original.isValid()) {
            if (!original.hasProperty("patternId")) {
                original.setProperty("patternId", Uuid().toString(), nullptr);
            }
            clip = original.createCopy();
            clip.setProperty("id", Uuid().toString(), nullptr);
            clip.setProperty("startBeat", (double) part.start / song.ppq, nullptr);
        } else {
            clip = makeClip(song, part, lane.second, channel.pitchRange);
            original = clip;
        }
        track.appendChild(clip, nullptr);
    }
}

}

var importProject(const File& file, Catalog& catalog, Tree& project, const File& sampleFolder) {
    auto song = read(file);
    resolveSlides(song);
    auto regions = arrangement(song);
    if (regions.empty()) {
        throw String("No supported pattern clips in the first FL Studio playlist");
    }
    auto next = newProject();
    next.setProperty("name", file.getFileNameWithoutExtension(), nullptr);
    next.setProperty("tempo", song.tempo, nullptr);
    std::map<int, Tree> tracks;
    for (auto& [lane, parts] : regions) {
        auto& track = tracks[lane.first];
        if (!track.isValid()) {
            track = makeTrack(song.rack[lane.first], lane.first);
            next.appendChild(track, nullptr);
        }
        placeClips(track, song, lane, parts);
    }
    next.setProperty("loop", true, nullptr);
    next.setProperty("loopEnd", jmax(0.0625, endBeat(next)), nullptr);
    const auto samples = prepareSamples(song, tracks, file.getParentDirectory(), sampleFolder);
    installPlugins(song, catalog, tracks, next);
    if (auto result = validate(next); result.failed()) {
        throw result.getErrorMessage();
    }
    project = next;
    return object({ { "tracks", (int) tracks.size() }, { "samples", samples },
            { "report", song.warnings.joinIntoString("\n") } });
}

}
