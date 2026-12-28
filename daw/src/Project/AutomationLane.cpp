#include "Project/AutomationLane.h"

namespace Daw {

using namespace juce;

void AutomationLane::bind(Tree track, int controller) {
    trackId = track["id"].toString();
    tempo = track.getParent()["tempo"];
    cc = controller;
    clips.clear();
    for (auto clip : track) {
        if (clip.hasType("clip") && laneOf(clip) == cc) {
            auto source = phrase(clip, tempo);
            const double start = (double) clip["startBeat"] * (60. / tempo);
            clips.push_back({ clip, Range<double>::withStartAndLength(start, source.durationSeconds),
                    std::move(source.controls) });
        }
    }
    std::sort(clips.begin(), clips.end(), [](const auto& a, const auto& b) {
        return a.seconds.getStart() < b.seconds.getStart();
    });
    double held = controllerDefault(cc);
    for (auto& region : clips) {
        AutomationTake::sort(region.points);
        if (!region.points.empty()) {
            held = AutomationTake::interpolatedValueAt(region.points, region.seconds.getLength());
        }
        region.held = held;
    }
}

int AutomationLane::valueAt(double seconds) const {
    return roundToInt(read(seconds).value);
}

AutomationLane::Reading AutomationLane::read(double seconds) const {
    auto it = std::upper_bound(clips.begin(), clips.end(), seconds, [](double time, const Region& r) {
        return time < r.seconds.getStart();
    });
    const double next = it == clips.end() ? std::numeric_limits<double>::infinity() : it->seconds.getStart();
    if (it == clips.begin()) {
        return { (double) controllerDefault(cc), next };
    }
    const auto& region = *std::prev(it);
    if (region.points.empty() || seconds >= region.seconds.getEnd()) {
        return { region.held, next };
    }
    return { AutomationTake::interpolatedValueAt(region.points, seconds - region.seconds.getStart()), next };
}

void AutomationLane::appendEdits(Array<var>& commands, const AutomationTake& take) const {
    if (take.points().empty()) {
        return;
    }
    const double scale = 60. / tempo;
    const double start = take.points().front().timeSeconds;
    const double end = take.points().back().timeSeconds;
    // A click has a single owner. A drag ending at a seam writes only up to it.
    const auto touched = [=](double left, double right) {
        return start < right && (start == end ? start >= left : end > left);
    };
    const auto gap = [&](double left, double right) {
        if (right <= left || !touched(left, right)) {
            return;
        }
        const double first = jmax(left / scale, 4. * std::floor(start / (4. * scale)));
        const double barEnd = 4. * std::ceil(end / (4. * scale));
        const double last = jmin(right / scale, barEnd > first ? barEnd : barEnd + 4.);
        if (last - first < 0.001) {
            return;
        }
        Phrase result;
        result.tempoBpm = tempo;
        result.controls = take.slice({ first * scale, last * scale }).points();
        commands.add(object({ { "type", "createAutomationClip" }, { "trackId", trackId },
                { "controller", cc }, { "startBeat", first }, { "lengthBeats", last - first },
                { "cc", events(result)["cc"] } }));
    };
    double cursor = 0.;
    for (const auto& region : clips) {
        gap(cursor, region.seconds.getStart());
        if (touched(region.seconds.getStart(), region.seconds.getEnd())) {
            auto part = take.slice(region.seconds);
            commands.add(part.edit(region.clip, region.points, tempo));
        }
        cursor = region.seconds.getEnd();
        if (cursor > end) {
            return;
        }
    }
    gap(cursor, 1000000. * scale);
}

}
