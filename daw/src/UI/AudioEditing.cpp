#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

static double snapAudioStart(double beat) {
    return jmax(0., std::round(beat * 4.) / 4.);
}

bool Workspace::isInterestedInDragSource(const SourceDetails& source) {
    return samples.getToggleState() && source.description.hasProperty("sample");
}

void Workspace::itemDragMove(const SourceDetails& source) {
    const auto point = source.localPosition;
    Area next;
    if (trackViewport().withTrimmedLeft(laneStart()).contains(point)) {
        const int row = rowAt(point.y);
        const double start = snapAudioStart(beatAt(point.x));
        const double beats = (double) source.description["seconds"] * (double) session.project()["tempo"] / 60.;
        const int x = xAt(start);
        const int width = jmax(3, xAt(start + beats) - x);
        next = (row < 0 ? Area(x, point.y - 16, width, 32) : clipRow(row).withX(x).withWidth(width))
                .getIntersection(trackViewport().withTrimmedLeft(laneStart()));
    }
    if (next != sampleTarget) {
        repaint(sampleTarget);
        sampleTarget = next;
        repaint(next);
    }
}

void Workspace::itemDragExit(const SourceDetails&) {
    repaint(sampleTarget);
    sampleTarget = {};
}

void Workspace::itemDropped(const SourceDetails& source) {
    itemDragExit(source);
    if (!isInterestedInDragSource(source) || !trackViewport().withTrimmedLeft(laneStart()).contains(source.localPosition)) {
        return;
    }
    const auto& data = source.description;
    audioDrop(File(data["sample"].toString()), source.localPosition.x, source.localPosition.y,
            { data["offset"], data["end"] });
}

void Workspace::audioDrop(const File& file, int x, int y, Range<int> range) {
    const bool onTimeline = timeline.contains(x, y) && x >= laneStart();
    const int index = onTimeline ? rowAt(y) : -1;
    auto track = onTimeline ? (index >= 0 ? rows[index].track : Tree()) : selectedTrack();
    const bool create = !track.hasType("track") || track.getChildWithName("instrument").isValid()
            || (!(bool) track["audio"] && track.getChildWithName("clip").isValid());
    const String trackId = create ? Uuid().toString() : track["id"].toString();
    const double start = onTimeline ? snapAudioStart(beatAt(x)) : session.audibleBeat();
    Array<var> commands;
    if (create) {
        commands.add(object({ { "type", "addTrack" }, { "trackId", trackId },
                { "name", file.getFileNameWithoutExtension() } }));
    }
    auto command = object({ { "type", "createAudioClip" }, { "trackId", trackId },
            { "path", file.getFullPathName() }, { "startBeat", start } });
    if (!range.isEmpty()) {
        command.getDynamicObject()->setProperty("offsetFrames", range.getStart());
        command.getDynamicObject()->setProperty("durationFrames", range.getLength());
    }
    commands.add(command);
    send(object({ { "type", "batch" }, { "commands", commands } }));
}

void Workspace::audioProperties(Tree clip) {
    auto* dialog = prompt("Audio clip", clip["name"].toString() + "   /   "
            + clip["sourceFrames"].toString() + " source frames");
    dialog->addTextEditor("gain", clip["gain"], "Gain (dB)");
    dialog->addTextEditor("rootNote", clip["rootNote"], "Root note (MIDI 0–127)");
    dialog->addTextEditor("offsetFrames", clip["offsetFrames"], "Source offset (frames)");
    dialog->addTextEditor("durationFrames", clip["durationFrames"], "Duration (frames)");
    dialog->addButton("Apply", 1, KeyPress(KeyPress::returnKey));
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    dialog->enterModalState(true, ModalCallbackFunction::create([safe = SafePointer<Workspace>(this), dialog, clip](int ok) {
        if (!safe || !ok || !clip.isAChildOf(safe->session.project())) {
            return;
        }
        auto cmd = object({ { "type", "setAudioClip" }, { "clipId", clip["id"] } });
        for (auto key : { "gain", "rootNote", "offsetFrames", "durationFrames" }) {
            const auto value = JSON::fromString(dialog->getTextEditorContents(key));
            if (!(value.isInt() || value.isDouble() || value.isInt64())) {
                safe->notice("Enter numeric values for all clip properties");
                return;
            }
            cmd.getDynamicObject()->setProperty(key, value);
        }
        safe->send(cmd);
    }), true);
}

void Workspace::paintAudioDetail(Graphics& g) {
    const auto tint = colour(boundClip.getParent());
    const double rate = boundClip["sourceRate"];
    const int frames = boundClip["sourceFrames"];
    const int start = boundClip["offsetFrames"];
    const int length = boundClip["durationFrames"];
    auto body = detail;
    auto bar = body.removeFromTop(34);
    g.setColour(palette.surface);
    g.fillRect(bar);
    g.setFont(FontOptions(14.f, Font::bold));
    g.setColour(tint);
    g.drawText(boundClip["name"].toString(), bar.removeFromLeft(bar.getWidth() / 4).reduced(12, 0),
            Justification::centredLeft);
    g.setFont(FontOptions(13.f));
    g.setColour(palette.text);
    const auto label = String(rate / 1000., 1) + " kHz     " + ((int) boundClip["sourceChannels"] == 1 ? "Mono" : "Stereo")
            + "      Gain  " + String((double) boundClip["gain"], 1) + " dB      Root  " + boundClip["rootNote"].toString()
            + "      Offset  " + String(start / rate, 3) + " s      Duration  " + String(length / rate, 3) + " s";
    g.drawText(label, bar.removeFromLeft(jmax(0, bar.getWidth() - 180)), Justification::centredLeft);
    g.setColour(palette.mutedText);
    g.drawText("Double-click to edit", bar.reduced(12, 0), Justification::centredRight);
    if (!AudioAsset::from(boundClip)) {
        g.setColour(palette.destructive);
        g.drawText("Missing or changed source  " + boundClip["audioPath"].toString(), body, Justification::centred);
        return;
    }
    body.reduce(14, 12);
    if (body.isEmpty()) {
        return;
    }
    const double step = frames / (double) body.getWidth();
    auto active = body.withLeft(body.getX() + roundToInt(start / step))
            .withRight(body.getX() + roundToInt((start + length) / step));
    g.setColour(tint.withAlpha(0.08f));
    g.fillRect(active);
    waveforms.paint(g, boundClip, body, tint, 0., step);
    g.setColour(palette.canvasBackground.withAlpha(0.68f));
    g.fillRect(body.withRight(active.getX()));
    g.fillRect(body.withLeft(active.getRight()));
    g.setColour(tint.withAlpha(0.65f));
    g.drawRect(active, 1);
}

}
