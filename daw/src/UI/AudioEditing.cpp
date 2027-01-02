#include "UI/Workspace.h"
#include "UI/SampleBrowser.h"

namespace Daw {

using namespace juce;

static double snapAudioStart(double beat) {
    return jmax(0., std::round(beat * 4.) / 4.);
}

bool Workspace::shouldDropFilesWhenDraggedExternally(const SourceDetails& source, StringArray& files,
        bool& canMoveFiles) {
    const auto& data = source.description;
    if (!samples.getToggleState() || (int) data["end"] > 0) {
        return false;
    }
    const auto path = data.getProperty("sampleFolder", data["sample"]).toString();
    if (!File::isAbsolutePath(path) || !File(path).exists()) {
        return false;
    }
    files.add(path);
    canMoveFiles = false;
    return true;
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
    handleUpdateNowIfNeeded();
    const bool onTimeline = timeline.contains(x, y) && x >= laneStart();
    const int index = onTimeline ? rowAt(y) : -1;
    auto track = onTimeline ? (index >= 0 ? rows[index].track : Tree()) : selectedTrack();
    const bool create = !track.hasType("track") || instrumentSlot(track).isValid() || (bool) track["studioKit"]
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
    const auto batch = object({ { "type", "batch" }, { "commands", commands } });
    if (browser && browser->withPreview(file, [this, command, batch, project = session.project()](AudioAsset::Ptr audio) {
        if (session.project() == project) {
            command.getDynamicObject()->setProperty("preparedAudio", var(audio.get()));
            send(batch);
        }
    })) {
        return;
    }
    send(batch);
}

}
