#include "Import/Flp.h"

namespace Daw::Flp {

using namespace juce;

namespace {

float fraction(const Event& note, int64 tick) {
    return jlimit(0.f, 1.f, (float) ((double) (tick - note.tick) / note.length));
}

void glide(Event& note, const Event& slide, float delta, StringArray& warnings) {
    auto& curve = note.pitch;
    const float start = fraction(note, slide.tick);
    const float stop = fraction(note, slide.tick + slide.length);
    if (start >= stop) {
        return;
    }
    const float from = curve.pitchAt(start);
    const auto span = jmin(slide.length, note.tick + note.length - slide.tick);
    const float target = from + delta * ((float) span / slide.length);
    const float to = jlimit(-48.f, 48.f, target);
    if (target != to) {
        warnings.addIfNotAlreadyThere("Clamped slide beyond the 48-semitone pitch range");
    }

    // A later marker can interrupt a slide already in flight.
    auto& points = curve.points;
    while (!points.empty() && points.back().time >= start) {
        points.pop_back();
    }
    if (points.empty() && start > 0.f) {
        points.push_back({ 0.f, 0.f });
    }
    points.push_back({ start, from });
    points.push_back({ stop, to });
    if (stop < 1.f) {
        points.push_back({ 1.f, to });
    }
    if (std::abs(to) > curve.range) {
        curve.range = std::abs(to) <= 12.f ? 12 : 48;
    }
}

void slideChord(std::vector<Event*>& held, const Event& slide, Song& song, size_t& remaining) {
    held.erase(std::remove_if(held.begin(), held.end(), [&](const auto* note) {
        return note->tick + note->length <= slide.tick;
    }), held.end());
    if (held.empty()) {
        song.warnings.addIfNotAlreadyThere("Skipped slide with no held note of its colour");
        return;
    }
    if (held.size() > remaining) {
        throw String("Too many FL Studio slide points");
    }
    remaining -= held.size();
    float highest = -48.f;
    for (auto* note : held) {
        highest = jmax(highest, note->key + note->pitch.pitchAt(fraction(*note, slide.tick)));
    }
    for (auto* note : held) {
        glide(*note, slide, slide.key - highest, song.warnings);
    }
}

void resolveLane(std::vector<Event>& notes, Song& song, size_t& remaining) {
    const auto marker = [](const Event& note) { return note.slide; };
    if (std::none_of(notes.begin(), notes.end(), marker)) {
        return;
    }
    std::stable_sort(notes.begin(), notes.end(), [](const Event& a, const Event& b) {
        return std::tie(a.tick, a.slide) < std::tie(b.tick, b.slide);
    });
    std::array<std::vector<Event*>, 16> active;
    for (auto& note : notes) {
        auto& held = active[note.colour];
        if (note.slide) {
            slideChord(held, note, song, remaining);
        } else {
            held.push_back(&note);
        }
    }
    notes.erase(std::remove_if(notes.begin(), notes.end(), marker), notes.end());
}

}

void resolveSlides(Song& song) {
    size_t remaining = 250000;
    for (auto& [id, pattern] : song.patterns) {
        for (auto it = pattern.lanes.begin(); it != pattern.lanes.end();) {
            if (it->first.second == -1) {
                resolveLane(it->second, song, remaining);
            }
            if (it->second.empty()) {
                it = pattern.lanes.erase(it);
            } else {
                ++it;
            }
        }
    }
}

}
