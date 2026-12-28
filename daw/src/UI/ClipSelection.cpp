#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

void Workspace::selectPrimary(Tree clip) {
    const String id = clip["id"];
    if (session.selection() != id) {
        send(object({ { "type", "selectClip" }, { "clipId", id } }));
    }
}

void Workspace::updateMarquee(const MouseEvent& e) {
    const auto lanes = trackViewport().withTrimmedLeft(laneStart());
    auto box = Area(e.getMouseDownPosition(), e.getPosition());
    if (box.getWidth() == 0) {
        box.setWidth(1);
    }
    const int top = jmax(lanes.getY(), box.getY());
    const int bottom = jmin(lanes.getBottom() - 1, box.getBottom());
    const int first = rowAt(top);
    const int last = rowAt(bottom);
    selection = beforeMarquee;
    marqueePrimary = {};
    marquee = {};
    if (first >= 0) {
        const auto start = trackBounds(first);
        const int finalRow = last >= 0 ? last : (int) rows.size() - 1;
        const auto end = trackBounds(finalRow);
        marquee = Area(box.getX(), start.getY(), box.getWidth(), end.getBottom() - start.getY())
                .getIntersection(lanes);
        for (int i = first; i <= finalRow; ++i) {
            for (auto clip : rows[i].track) {
                if (clip.hasType("clip") && laneOf(clip) == rows[i].controller
                        && marquee.intersects(clipBounds(clip, clipRow(i)))) {
                    selection.emplace(clip["id"].toString(), clip);
                    if (!marqueePrimary.isValid() || (marqueePrimary.getParent() == clip.getParent()
                            && (double) clip["startBeat"] < (double) marqueePrimary["startBeat"])) {
                        marqueePrimary = clip;
                    }
                }
            }
        }
    }
    repaint(timeline);
}

double Workspace::snapDrag(const MouseEvent& e) const {
    const double delta = beatAt(e.x) - beatAt(e.getMouseDownX());
    const double pixels = (timeline.getWidth() - laneStart()) / span;
    const double step = pixels < 18. ? 4. : pixels < 48. ? 1. : pixels < 96. ? 0.5 : 0.25;
    const bool moving = gesture == Gesture::Move || gesture == Gesture::Duplicate;
    const double start = dragging["startBeat"];
    const double anchor = moving ? start : original;
    const double target = e.mods.isAltDown() ? anchor + delta : step * std::round((anchor + delta) / step);
    if (moving) {
        const auto snapped = target - start;
        return placement.nearest(gesture == Gesture::Duplicate && snapped == 0. ? delta : snapped);
    }
    const double end = start + (double) dragging["lengthBeats"];
    const double shortest = jmin(e.mods.isAltDown() ? 0.001 : step, end - start);
    const bool trimLeft = gesture == Gesture::Left;
    double low = trimLeft ? jmax(0., start - (double) dragging["offset"]) : start + shortest;
    double high = trimLeft ? end - shortest : 1000000.;
    if (isAudioClip(dragging)) {
        if (!trimLeft) {
            const auto available = (int) dragging["sourceFrames"] - (int) dragging["offsetFrames"];
            high = start + available / framesPerBeat(dragging, session.project()["tempo"]);
        }
        return jlimit(low, jmax(low, high), target);
    }
    for (auto clip : dragging.getParent()) {
        if (clip != dragging && clip.hasType("clip") && laneOf(clip) == laneOf(dragging)) {
            const double beat = clip["startBeat"];
            if (beat < start && trimLeft) {
                low = jmax(low, beat + (double) clip["lengthBeats"]);
            } else if (beat > start && !trimLeft) {
                high = jmin(high, beat);
            }
        }
    }
    return jlimit(low, high, target);
}

void Workspace::moveSelection(double delta, bool duplicate) {
    if (delta == 0. || selection.empty()) {
        return;
    }
    Array<var> commands;
    StringArray copies;
    String primary;
    for (const auto& [id, clip] : selection) {
        auto command = object({ { "type", duplicate ? "duplicateClip" : "moveClip" }, { "clipId", id },
                { "startBeat", (double) clip["startBeat"] + delta } });
        if (duplicate) {
            const String newId = Uuid().toString();
            command.getDynamicObject()->setProperty("newId", newId);
            copies.add(newId);
            if (clip == dragging) {
                primary = newId;
            }
        }
        commands.add(command);
    }
    auto result = send(commands.size() == 1 ? commands[0]
            : object({ { "type", "batch" }, { "commands", commands }, { "keepSelection", true } }));
    if (duplicate && result.isObject()) {
        selection.clear();
        for (const auto& id : copies) {
            selection.emplace(id, locate(session.project(), id));
        }
        const auto selected = selection.find(primary);
        if (selected != selection.end()) {
            selectPrimary(selected->second);
        }
    }
}

}
