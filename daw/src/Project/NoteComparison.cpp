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
    double start = 0.;
    double length = 0.;
    double offset = 0.;
};

using Lanes = std::map<String, Lane>;

Lanes lanes(const var& document, StringArray& order, const Lanes& known) {
    Lanes result;
    for (int i = 0; i < document["children"].size(); ++i) {
        const auto& track = document["children"][i];
        for (int j = 0; j < track["children"].size(); ++j) {
            const auto& clip = track["children"][j];
            if (!clip["notes"].isArray()) {
                continue;
            }
            const String id = clip["id"];
            if (!known.count(id)) {
                order.add(id);
            }
            result.emplace(id, Lane { track["id"], track["name"], id,
                    clip.getProperty("patternId", id), clip["name"], clip["notes"],
                    clip["startBeat"], clip["lengthBeats"], clip["offset"] });
        }
    }
    return result;
}

Mark mark(const var& note, Side side) {
    return { note["beat"], note["duration"], note["pitch"], note.getProperty("velocity", 100), side, note["eventId"],
            false, -1, readExpression(note["expression"]) };
}

bool sameTiming(const Mark& a, const Mark& b) {
    return std::abs(a.beat - b.beat) < 1.e-8 && std::abs(a.duration - b.duration) < 1.e-8;
}

bool sameNote(const Mark& a, const Mark& b) {
    return a.pitch == b.pitch && a.velocity == b.velocity && sameTiming(a, b) && a.expression == b.expression;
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
                note.velocityChanged = note.velocity != prior->second.velocity;
                prior->second.velocityChanged = note.velocityChanged;
                const Amaranth::NoteCurve& oldPitch = prior->second.expression;
                note.pitchCurveChanged = !(oldPitch == note.expression) && (!oldPitch.empty() || !note.expression.empty());
                prior->second.pitchCurveChanged = note.pitchCurveChanged;
                note.otherPitch = prior->second.pitch;
                prior->second.otherPitch = note.pitch;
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

String changedField(const Mark& a, const Mark& b) {
    if (!sameTiming(a, b) || a.expression.modulation != b.expression.modulation) {
        return {};
    }
    if (b.pitchCurveChanged) {
        return a.pitch == b.pitch && !b.velocityChanged ? "pitchCurve" : String();
    }
    if (a.pitch != b.pitch) {
        return b.velocityChanged ? String() : "pitch";
    }
    return b.velocityChanged ? "velocity" : String();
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
                result.push_back({ current, current, {}, {} });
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

double NoteComparison::patternBeat(double projectBeat, bool before) const {
    for (const auto& clip : before ? currentClips : incomingClips) {
        const auto local = projectBeat - clip.start;
        if (local >= 0. && local < clip.length) {
            return local + clip.offset;
        }
    }
    return -1.;
}

NoteComparison::Summary NoteComparison::summarize(const var& before, const var& after) {
    NoteComparison diff;
    const auto marks = changes(before, after, diff);
    const int count = diff.added + diff.removed + diff.modified;
    Summary result;
    result.count = count;
    if (count == 0) {
        return result;
    }
    if (diff.added || diff.removed) {
        if (count == diff.added || count == diff.removed) {
            result.field = diff.added ? "add" : "remove";
            if (count == 1) {
                for (const auto& note : marks) {
                    if (note.side != Side::Shared) {
                        (diff.added ? result.after : result.before) = note.pitch;
                        break;
                    }
                }
            }
        }
        return result;
    }

    // changes emits each modified event as an adjacent old/new pair.
    for (size_t i = 0; i < marks.size(); ++i) {
        if (marks[i].side != Side::Current) {
            continue;
        }
        const auto& a = marks[i];
        const auto& b = marks[++i];
        const auto field = changedField(a, b);
        if (field.isEmpty() || (result.field.isNotEmpty() && field != result.field)) {
            return { {}, {}, {}, {}, count };
        }
        result.field = field;
        if (count == 1) {
            result.event = b.id;
            if (!b.pitchCurveChanged) {
                result.before = b.velocityChanged ? a.velocity : a.pitch;
            }
            result.after = b.velocityChanged ? b.velocity : b.pitch;
        }
    }
    return result;
}

void NoteComparison::compareNotes(const var& before, const var& after) {
    auto notes = changes(before, after, *this);
    if (!(added || removed || modified)) {
        return;
    }
    for (const auto& note : notes) {
        bars = jmax(bars, (int) std::ceil((note.beat + note.duration) / 4.));
    }
    passages = changedPassages(notes);
    if (bars <= 4 && notes.size() <= maximumMarks) {
        const Range<int> changed(passages.front().firstBar, passages.back().lastBar + 1);
        passages.clear();
        passages.push_back({ 0, bars - 1, std::move(notes), changed });
    } else {
        for (auto& page : passages) {
            page.changedBars = { page.firstBar, page.lastBar + 1 };
            addContext(page, notes);
            // Passages group note starts, but a pitch edit can be anywhere along a held note.
            for (const auto& note : page.marks) {
                if (note.pitchCurveChanged) {
                    page.lastBar = jmax(page.lastBar, (int) std::ceil((note.beat + note.duration) / 4.) - 1);
                }
            }
        }
    }
}

NoteComparison NoteComparison::comparePattern(const var& owner, const var& clip, const var& incoming,
        const var& ids, bool copy) {
    NoteComparison diff;
    diff.track = owner["name"].toString();
    diff.pattern = clip["name"].toString();
    for (const auto& id : *ids.getArray()) {
        diff.placements.add(id);
    }
    for (const auto& placement : *owner["children"].getArray()) {
        if (copy ? placement["id"] == clip["id"] : diff.placements.contains(placement["id"].toString())) {
            const Placement item { placement["startBeat"], placement["lengthBeats"], placement["offset"] };
            diff.incomingClips.push_back(item);
            diff.bars = jmax(diff.bars, (int) std::ceil((item.offset + item.length) / 4.));
        }
    }
    if (!copy) {
        diff.currentClips = diff.incomingClips;
    }
    diff.compareNotes(copy ? var() : clip["notes"], incoming);
    return diff;
}

std::vector<NoteComparison> NoteComparison::compare(const var& current, const var& incoming) {
    StringArray order;
    auto before = lanes(current, order, {});
    auto after = lanes(incoming, order, before);
    using Owners = std::tuple<String, String, String, String>;
    std::map<Owners, size_t> groups;
    std::vector<NoteComparison> patterns;
    for (const auto& id : order) {
        const auto& a = before[id];
        const auto& b = after[id];
        auto [it, first] = groups.try_emplace({ a.trackId, a.pattern, b.trackId, b.pattern }, patterns.size());
        if (first) {
            patterns.emplace_back();
        }
        auto& diff = patterns[it->second];
        diff.placements.add(id);
        if (a.length > 0.) {
            diff.currentClips.push_back({ a.start, a.length, a.offset });
        }
        if (b.length > 0.) {
            diff.incomingClips.push_back({ b.start, b.length, b.offset });
        }
        const auto end = jmax(a.offset + a.length, b.offset + b.length);
        diff.bars = jmax(diff.bars, (int) std::ceil(end / 4.));
    }
    std::vector<NoteComparison> result;
    for (auto& diff : patterns) {
        const auto& id = diff.placements[0];
        const auto& a = before.at(id);
        const auto& b = after.at(id);
        const auto& label = a.id.isEmpty() ? b : a;
        diff.track = label.track;
        diff.pattern = label.name;
        diff.compareNotes(a.notes, b.notes);
        if (diff.passages.empty()) {
            continue;
        }
        result.push_back(std::move(diff));
    }
    return result;
}

}
