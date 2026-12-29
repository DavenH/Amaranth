#include <algorithm>
#include <tuple>
#include <unordered_map>

#include "Project/NoteComparison.h"

namespace Daw {

using namespace juce;
using Mark = NoteComparison::Mark;
using Side = NoteComparison::Side;
using Passage = NoteComparison::Passage;

namespace {

struct Lane {
    String trackId;
    String track;
    String id;
    String pattern;
    String name;
    var notes;
};

using Lanes = std::map<String, Lane>;

Lanes lanes(const var& document) {
    Lanes result;
    for (int i = 0; i < document["children"].size(); ++i) {
        const auto& track = document["children"][i];
        for (int j = 0; j < track["children"].size(); ++j) {
            const auto& clip = track["children"][j];
            if (!clip["notes"].isArray()) {
                continue;
            }
            const String id = clip["id"];
            result.emplace(id, Lane { track["id"], track["name"], id,
                    clip.getProperty("patternId", id), clip["name"], clip["notes"] });
        }
    }
    return result;
}

Mark mark(const var& note, Side side) {
    return { note["beat"], note["duration"], note["pitch"], note.getProperty("velocity", 100), side, note["eventId"] };
}

bool sameNote(const Mark& a, const Mark& b) {
    return a.pitch == b.pitch && a.velocity == b.velocity && std::abs(a.beat - b.beat) < 1.e-8
            && std::abs(a.duration - b.duration) < 1.e-8;
}

std::vector<Mark> changes(const var& before, const var& after, NoteComparison& summary) {
    std::unordered_map<String, Mark> old;
    for (int i = 0; i < before.size(); ++i) {
        auto note = mark(before[i], Side::Current);
        old.emplace(note.id, note);
    }
    std::vector<Mark> result;
    for (int i = 0; i < after.size(); ++i) {
        auto note = mark(after[i], Side::Incoming);
        const auto prior = old.find(note.id);
        if (prior == old.end()) {
            ++summary.added;
        } else {
            if (sameNote(prior->second, note)) {
                note.side = Side::Shared;
            } else {
                ++summary.modified;
                result.push_back(prior->second);
            }
            old.erase(prior);
        }
        result.push_back(note);
    }
    summary.removed = (int) old.size();
    for (const auto& entry : old) {
        result.push_back(entry.second);
    }
    return result;
}

int bar(const Mark& note) {
    return (int) (note.beat / 4.);
}

std::vector<Passage> changedPassages(std::vector<Mark>& notes) {
    std::sort(notes.begin(), notes.end(), [](const Mark& a, const Mark& b) {
        return std::tie(a.beat, a.pitch, a.id, a.side) < std::tie(b.beat, b.pitch, b.id, b.side);
    });
    constexpr int maxChangedBars = 8;
    constexpr auto limit = NoteComparison::maximumMarks;
    std::vector<Passage> result;
    for (size_t start = 0; start < notes.size();) {
        size_t end = start;
        while (end < notes.size() && end - start < limit && bar(notes[end]) == bar(notes[start])) {
            ++end;
        }
        if (std::any_of(notes.begin() + start, notes.begin() + end, [](const Mark& m) { return m.side != Side::Shared; })) {
            const auto current = bar(notes[start]);
            if (result.empty() || current > result.back().lastBar + 1
                    || current - result.back().firstBar >= maxChangedBars
                    || result.back().marks.size() + end - start > limit) {
                result.push_back({ current, current, {} });
            }
            auto& page = result.back();
            page.lastBar = current;
            page.marks.insert(page.marks.end(), notes.begin() + start, notes.begin() + end);
        }
        start = end;
    }
    return result;
}

void addContext(Passage& page, const std::vector<Mark>& notes) {
    for (int side : { -1, 1 }) {
        const int neighbour = side < 0 ? page.firstBar - 1 : page.lastBar + 1;
        auto first = std::lower_bound(notes.begin(), notes.end(), neighbour,
                [](const Mark& m, int b) { return bar(m) < b; });
        auto end = first;
        while (end != notes.end() && bar(*end) == neighbour && end->side == Side::Shared
                && page.marks.size() + (size_t) (end - first) < NoteComparison::maximumMarks) {
            ++end;
        }
        if (end != first && (end == notes.end() || bar(*end) != neighbour)) {
            page.marks.insert(side < 0 ? page.marks.begin() : page.marks.end(), first, end);
            page.firstBar = jmin(page.firstBar, neighbour);
            page.lastBar = jmax(page.lastBar, neighbour);
        }
    }
}

}

std::vector<NoteComparison> NoteComparison::compare(const var& current, const var& incoming) {
    auto before = lanes(current);
    auto after = lanes(incoming);
    using Owners = std::tuple<String, String, String, String>;
    std::map<Owners, NoteComparison> groups;
    for (const auto& [id, lane] : after) {
        before.try_emplace(id);
    }
    for (const auto& [id, a] : before) {
        const auto& b = after[id];
        auto [it, first] = groups.try_emplace({ a.trackId, a.pattern, b.trackId, b.pattern });
        auto& diff = it->second;
        diff.placements.add(id);
        if (!first) {
            continue;
        }
        const auto& label = a.id.isEmpty() ? b : a;
        diff.track = label.track;
        diff.pattern = label.name;
        auto notes = changes(a.notes, b.notes, diff);
        if (diff.added || diff.removed || diff.modified) {
            diff.passages = changedPassages(notes);
            for (auto& page : diff.passages) {
                addContext(page, notes);
            }
        }
    }
    std::vector<NoteComparison> result;
    for (auto& entry : groups) {
        if (!entry.second.passages.empty()) {
            result.push_back(std::move(entry.second));
        }
    }
    return result;
}

}
