#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

void Workspace::audioDrop(const File& file, int x, int y) {
    const bool onTimeline = timeline.contains(x, y) && x >= laneStart();
    const int index = onTimeline ? rowAt(y) : -1;
    auto track = onTimeline ? (index >= 0 ? rows[index].track : Tree()) : selectedTrack();
    const bool create = !track.hasType("track") || track.getChildWithName("instrument").isValid()
            || (!(bool) track["audio"] && track.getChildWithName("clip").isValid());
    const String trackId = create ? Uuid().toString() : track["id"].toString();
    const double start = onTimeline ? jmax(0., std::round(beatAt(x) * 4.) / 4.) : session.audio().position.load();
    Array<var> commands;
    if (create) {
        commands.add(object({ { "type", "addTrack" }, { "trackId", trackId },
                { "name", file.getFileNameWithoutExtension() } }));
    }
    commands.add(object({ { "type", "createAudioClip" }, { "trackId", trackId },
            { "path", file.getFullPathName() }, { "startBeat", start } }));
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
