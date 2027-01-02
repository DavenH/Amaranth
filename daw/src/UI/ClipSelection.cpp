#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

void Workspace::trimToLastNote(Tree clip) {
    if (!clip.hasProperty("notes") || !clip.isAChildOf(session.project())) {
        return;
    }
    const double length = clip["lengthBeats"];
    double end = 0.;
    // At 60 BPM the visible phrase is already in placement-relative beats.
    for (const auto& note : phrase(clip, 60.).notes) {
        end = jmax(end, note.startSeconds + note.durationSeconds);
    }
    if (end <= 0. || end >= length) {
        notice(end <= 0. ? "No notes to trim to" : "Clip ends at last note");
        return;
    }
    send(object({ { "type", "resizeClip" }, { "clipId", clip["id"] }, { "lengthBeats", jmax(.001, end) } }));
}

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

Range<double> Workspace::availableClipRange(Tree placement) {
    const double start = placement["startBeat"];
    Range<double> available(0., 1000000.);
    for (auto clip : placement.getParent()) {
        if (!clip.hasType("clip") || clip == placement || laneOf(clip) != laneOf(placement)) {
            continue;
        }
        const double beat = clip["startBeat"];
        if (beat < start) {
            available.setStart(jmax(available.getStart(), beat + (double) clip["lengthBeats"]));
        } else {
            available.setEnd(jmin(available.getEnd(), beat));
        }
    }
    return available;
}

double Workspace::snapDrag(const MouseEvent& e) const {
    const double delta = beatAt(e.x) - beatAt(e.getMouseDownX());
    const bool moving = gesture == Gesture::Move || gesture == Gesture::Duplicate;
    const double start = dragging["startBeat"];
    const double anchor = moving ? start : original;
    const double target = snapBeat(anchor + delta, e.mods.isAltDown());
    if (moving) {
        const auto snapped = target - start;
        return placement.nearest(gesture == Gesture::Duplicate && snapped == 0. ? delta : snapped);
    }
    const double end = start + (double) dragging["lengthBeats"];
    const double shortest = jmin(e.mods.isAltDown() ? 0.001 : gridStep(), end - start);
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
    const auto available = availableClipRange(dragging);
    low = jmax(low, available.getStart());
    high = jmin(high, available.getEnd());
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
