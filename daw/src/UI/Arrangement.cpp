#include "UI/Workspace.h"
#include "UI/TrackHeader.h"
#include "UI/SpectrumLane.h"
#include "Midi/MidiPatternMiniMap.h"

namespace Daw {

using namespace juce;

namespace {
constexpr int trackButtonRow = 40;
constexpr int midiTitleHeight = 18;

void paintAddTarget(Graphics& g, Rectangle<float> box, const Theme& palette, bool hover, float plusX) {
    g.setColour(palette.strongBorder.withAlpha(hover ? 0.24f : 0.12f));
    g.fillRoundedRectangle(box, 4.f);
    g.setColour(hover ? palette.text : palette.mutedText);
    const auto y = box.getCentreY();
    g.drawLine(plusX - 5, y, plusX + 5, y, 1.6f);
    g.drawLine(plusX, y - 5, plusX, y + 5, 1.6f);
}
}

Workspace::TrackButton::TrackButton(const String& label, const Theme& theme) :
        TextButton("+ " + label)
    ,   palette(theme) {
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void Workspace::TrackButton::paintButton(Graphics& g, bool over, bool down) {
    paintAddTarget(g, getLocalBounds().toFloat(), palette, over || down, 14.f);
    g.setFont(FontOptions(14.f));
    g.drawText(getButtonText().substring(2), getLocalBounds().withTrimmedLeft(25), Justification::centredLeft);
}

Colour Workspace::colour(Tree track) const {
    if (track.hasType("master")) {
        return palette.master;
    }
    const auto custom = track["colour"].toString();
    if (custom.isNotEmpty()) {
        return Colour::fromString(custom).withAlpha(1.f);
    }
    return palette.tracks[jmax(0, track.getParent().indexOf(track) - 1) % std::size(palette.tracks)];
}

Tree Workspace::selectedTrack() const {
    return find(session.project(), currentTrack);
}

void Workspace::layoutTimeline() {
    constexpr int automationHeight = 40;
    constexpr int minLane = 50;
    const int height = trackViewport().getHeight() - trackButtonRow;
    signalHeight = jlimit(0, 72, height - minLane);
    const int extra = ((int) rows.size() - (int) tracks.size()) * automationHeight
            + ((int) signals.size() - (int) signals.count("master")) * signalHeight;
    const int notesHeight = jlimit(minLane, 92, (height - extra) / jmax(1, (int) tracks.size()));
    int y = 0;
    for (auto& lane : rows) {
        lane.top = y;
        lane.height = lane.controller < 0 ? notesHeight : automationHeight;
        if (lane.controller < 0 && signals.count(lane.track["id"].toString())) {
            lane.height += signalHeight;
        }
        y += lane.height;
    }
    lastFirstRow = 0;
    while (lastFirstRow + 1 < (int) rows.size() && rows[(size_t) lastFirstRow].top + height < y) {
        ++lastFirstRow;
    }
    firstRow = jmin(firstRow, lastFirstRow);
    layoutTrackButtons();
}

void Workspace::layoutTrackButtons() {
    const int y = rows.empty() ? masterLane.getBottom() : trackBounds((int) rows.size() - 1).getBottom();
    const bool visible = !timeline.isEmpty() && y + trackButtonRow <= timeline.getBottom();
    addPlugin.setVisible(visible);
    addSteps.setVisible(visible);
    auto row = Area(0, y, 164, trackButtonRow).reduced(9, 6);
    addPlugin.setBounds(row.removeFromLeft(72));
    addSteps.setBounds(row.withTrimmedLeft(6));
}

Workspace::Area Workspace::trackBounds(int index) const {
    const auto& lane = rows[(size_t) index];
    return timeline.withY(masterLane.getBottom() + lane.top - rows[(size_t) firstRow].top).withHeight(lane.height);
}

Workspace::Area Workspace::signalBounds(int index) const {
    const auto track = trackBounds(index).withTrimmedLeft(laneStart());
    return track.withTop(track.getBottom() - signalHeight);
}

Workspace::Area Workspace::clipRow(int index) const {
    const auto& row = rows[index];
    const bool expanded = row.controller < 0 && signals.count(row.track["id"].toString());
    return trackBounds(index).withTrimmedBottom(expanded ? signalHeight : 0);
}

int Workspace::rowAt(int y) const {
    for (int i = firstRow; i < (int) rows.size(); ++i) {
        if (trackBounds(i).getVerticalRange().contains(y)) {
            return i;
        }
    }
    return -1;
}

Workspace::Area Workspace::clipBounds(Tree clip, Area row) const {
    double start = clip["startBeat"];
    double end = start + (double) clip["lengthBeats"];
    if (gesture == Gesture::Move && selection.count(clip["id"])) {
        start += dragValue;
        end += dragValue;
    } else if (dragging == clip) {
        if (gesture == Gesture::Right) {
            end = dragValue;
        } else if (gesture == Gesture::Left) {
            start = dragValue;
        }
    }
    if (isAudioClip(clip)) {
        row = waveforms.row(clip, row);
        return { xAt(start), row.getY(), jmax(3, xAt(end) - xAt(start)), row.getHeight() - 1 };
    }
    return { xAt(start) + 1, row.getY(), jmax(3, xAt(end) - xAt(start) - 2), row.getHeight() - 1 };
}

static double appendLength(Tree track, int controller, double length) {
    return controller < 0 && (bool) track["steps"] ? 4. : length;
}

Workspace::Area Workspace::nextClipBounds(int index) const {
    if (((bool) rows[index].track["audio"] || (bool) rows[index].track["room"]) && rows[index].controller < 0) {
        return {};
    }
    const auto start = rows[index].end;
    const int end = xAt(start);
    const int bar = xAt(4. * std::round(start / 4.));
    const int x = std::abs(end - bar) <= 1 ? bar : end;
    const auto row = clipRow(index).withTrimmedBottom(1);
    const int barWidth = xAt(firstBeat + 4.) - laneStart();
    const auto ghost = row.withX(x).withWidth(jmax(30, barWidth))
            .getIntersection(trackViewport().withTrimmedLeft(laneStart())).reduced(3);
    return ghost.getWidth() >= 20 && ghost.getHeight() >= 20 ? ghost : Area();
}

void Workspace::paintTimeline(Graphics& g) {
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(timeline);
    auto top = timeline.withHeight(ruler);
    g.setColour(palette.insetBackground);
    g.fillRect(timeline);
    g.setColour(palette.surface);
    g.fillRect(timeline.withWidth(laneStart()));
    g.setColour(palette.rulerSurface);
    g.fillRect(top);
    g.setColour(palette.text);
    g.setFont(Theme::boldFont(13.f));
    g.drawText("Arrangement", top.withLeft(12).withRight(samples.getX() - 10), Justification::centredLeft);
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        paintTrack(g, i, trackBounds(i));
    }
    for (const auto& strip : strips) {
        if (strip.bounds.intersects(trackViewport()) && g.clipRegionIntersects(strip.bounds)) {
            paintStrip(g, strip);
        }
    }
    if (maxOffset > 0) {
        g.setColour(palette.mutedText);
        const auto offset = top.withLeft(routing.getRight() + 2).withRight(zoomOut.getX() - 2);
        g.drawText(String(insertOffset + 1) + "+", offset, Justification::centredLeft);
    }
    g.reduceClipRegion(timeline.withTrimmedLeft(laneStart()));
    paintRuler(g);
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        const auto notes = clipRow(i);
        if (notes.getHeight() < rows[i].height) {
            const auto& signal = signals.at(rows[i].track["id"].toString());
            const auto area = signalBounds(i);
            if (signal.view && g.clipRegionIntersects(area)) {
                signal.view->paint(g, area, firstBeat, span);
            }
        }
        if (!g.clipRegionIntersects(notes)) {
            continue;
        }
        const auto ghost = auditionScore.isValid() ? Area() : nextClipBounds(i);
        if (!ghost.isEmpty()) {
            const auto box = ghost.toFloat();
            paintAddTarget(g, box, palette, ghost == controlHover, box.getCentreX());
        }
        for (auto clip : auditionScore.isValid() ? rows[i].sounding : rows[i].track) {
            if (clip.hasType("clip") && laneOf(clip) == rows[i].controller) {
                const auto bounds = clipBounds(clip, notes);
                const bool selected = selection.count(clip["id"]) != 0;
                const bool copy = selected && gesture == Gesture::Duplicate && dragValue != 0.;
                paintClip(g, clip, bounds, selected && !copy);
                if (copy) {
                    const double start = clip["startBeat"];
                    const int dx = xAt(start + dragValue) - xAt(start);
                    paintClip(g, clip, bounds.translated(dx, 0), true);
                }
            }
        }
    }
    if (marquee.getWidth() > 3) {
        const auto box = marquee.toFloat().reduced(1.5f);
        g.setColour(palette.focus.withAlpha(0.15f));
        g.fillRoundedRectangle(box, 7.f);
        g.setColour(palette.focus.withAlpha(0.95f));
        g.drawRoundedRectangle(box, 7.f, 2.5f);
    }
}

namespace {

String hoverLabel(const String& hint) {
    if (hint.isEmpty()) {
        return {};
    }
    auto words = StringArray::fromTokens(hint, false);
    words.removeEmptyStrings();
    if (words.size() > 5) {
        // Keep identifying suffixes such as channel numbers.
        return words.joinIntoString(" ", 0, 3) + "... " + words.joinIntoString(" ", words.size() - 2);
    }
    return words.joinIntoString(" ");
}

}

static int trimWidth(Rectangle<int> clip) {
    return jmin(6, clip.getWidth() / 4);
}

void Workspace::mouseMove(const MouseEvent& event) {
    Area target;
    String hint;
    MouseCursor cursor;
    if (loopStrip().contains(event.getPosition())) {
        const bool edge = oppositeLoopEdge(event.x).has_value() && !event.mods.isShiftDown();
        cursor = edge ? MouseCursor::LeftRightResizeCursor : MouseCursor::CrosshairCursor;
        hint = edge ? "Drag loop boundary" : "Drag to set loop";
        target = loopStrip();
    } else if (divider.contains(event.getPosition())) {
        target = divider;
        cursor = MouseCursor::UpDownResizeCursor;
        hint = "Double-click to reset split";
    } else if (mixer.contains(event.getPosition())) {
        target = mixerControlAt(event.getPosition(), event.mods.isShiftDown(), hint, cursor);
    } else if (auditionScore.isValid() && trackViewport().withTrimmedLeft(laneStart()).contains(event.getPosition())) {
        target = trackViewport().withTrimmedLeft(laneStart());
        hint = "Clips locked during history audition";
    } else if (timeline.contains(event.getPosition()) && event.y >= masterLane.getBottom()) {
        const int index = rowAt(event.y);
        if (auto map = rollMapAt(index, event)) {
            cursor = map->viewport(*roll).contains(event.getPosition())
                    ? MouseCursor::DraggingHandCursor : MouseCursor::PointingHandCursor;
        } else if (index >= 0 && nextClipBounds(index).contains(event.getPosition())) {
            target = nextClipBounds(index);
            cursor = MouseCursor::PointingHandCursor;
        } else if (index >= 0 && selection.size() == 1 && selection.count(boundId)
                && rows[index].track == boundClip.getParent() && rows[index].controller == laneOf(boundClip)
                && !event.mods.isAnyModifierKeyDown()) {
            const auto box = clipBounds(boundClip, clipRow(index));
            if (box.contains(event.getPosition()) && !box.reduced(trimWidth(box), 0).contains(event.getPosition())) {
                cursor = MouseCursor::LeftRightResizeCursor;
            }
        }
    }
    updateHover(target, hoverLabel(hint));
    setMouseCursor(cursor);
}

void Workspace::updateHover(Area target, const String& hint) {
    if (target == controlHover && hint == getTooltip()) {
        return;
    }
    if (controlHover.getWidth() == 24 || target.getWidth() == 24) {
        repaint(mixer.expanded(20, 0));
    }
    repaint(controlHover);
    repaint(target);
    controlHover = target;
    setTooltip(hint);
    if (hint.isEmpty()) {
        tooltips.hideTip();
    } else {
        const Point<int> anchor(target.getCentreX(), target.getY());
        tooltips.displayTip(localPointToGlobal(anchor), hint);
    }
}

void Workspace::mouseExit(const MouseEvent&) {
    updateHover({}, {});
    setMouseCursor(MouseCursor::NormalCursor);
}

void Workspace::paintTrack(Graphics& g, int index, Area row) {
    const auto& lane = rows[index];
    auto track = lane.track;
    auto tint = colour(track);
    const bool selected = currentTrack == track["id"].toString();
    const bool alternate = track.getParent().indexOf(track) % 2 == 0;
    g.setColour(alternate ? palette.insetBackground.interpolatedWith(palette.surface, 0.42f)
                          : palette.insetBackground);
    g.fillRect(row);
    const auto label = row.withWidth(laneStart());
    if (!g.clipRegionIntersects(label)) {
        return;
    }
    g.setColour(selected ? palette.surface.interpolatedWith(palette.areaSelection, 0.38f) : palette.surface);
    g.fillRect(label);
    g.setColour(tint);
    g.fillRect(row.withWidth(selected ? 6 : 3));
    if (lane.controller >= 0) {
        paintController(g, index);
        return;
    }
    if (!g.clipRegionIntersects(label.withTrimmedTop(TrackHeader::meterHeight))) {
        return;
    }
    const auto instrument = instrumentSlot(track);
    const bool missing = instrument.isValid() && !session.busy() && !session.audio().plugin(instrument["id"]);
    TrackHeader(clipRow(index).withWidth(laneStart())).paint(g, track, palette, tint,
            signalMode(track["id"]), controlHover, missing);
}

void Workspace::repaintRollPreview() {
    if (!roll || !roll->isVisible() || timeline.isEmpty() || laneOf(boundClip) >= 0) {
        return;
    }
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        if (rows[i].track == boundClip.getParent() && rows[i].controller < 0) {
            repaint(clipBounds(boundClip, clipRow(i)).getIntersection(trackViewport().withTrimmedLeft(laneStart())));
            return;
        }
    }
}

static Rectangle<int> notePreviewBounds(Rectangle<int> clip) {
    return clip.withTrimmedTop(midiTitleHeight).reduced(4, 3);
}

Workspace::Area Workspace::RollMap::viewport(const Amaranth::PresetMidiEditor& editor) const {
    const auto time = editor.visibleTime();
    const auto notes = editor.visiblePitchRange();
    const auto x = [&](double seconds) {
        return bounds.getX() + roundToInt(seconds * bounds.getWidth() / duration);
    };
    const auto y = [&](int pitch) {
        return bounds.getBottom() - roundToInt((pitch - pitches.getStart()) * (double) bounds.getHeight() / pitches.getLength());
    };
    const int left = jmin(bounds.getRight() - 1, x(time.getStart()));
    const int right = jmax(left + 1, x(time.getEnd()));
    return Area::leftTopRightBottom(left, y(notes.getEnd()), right, y(notes.getStart()));
}

std::optional<Workspace::RollMap> Workspace::rollMapAt(int index, const MouseEvent& event) const {
    if (index < 0 || !roll || !roll->isVisible() || selection.size() != 1 || !selection.count(boundId)
            || rows[index].controller >= 0 || rows[index].track != boundClip.getParent()
            || event.mods.isAnyModifierKeyDown() || event.mods.isPopupMenu()) {
        return {};
    }
    const auto clip = clipBounds(boundClip, clipRow(index));
    const auto bounds = notePreviewBounds(clip);
    if (clip.getWidth() <= 10 || !bounds.contains(event.getPosition())
            || !clip.reduced(trimWidth(clip), 0).contains(event.getPosition())) {
        return {};
    }
    const auto it = previews.find(boundId);
    if (it == previews.end() || it->second.phrase.notes.empty()) {
        return {};
    }
    RollMap map { bounds, roll->overviewPitches(), it->second.phrase.durationSeconds };
    if (map.viewport(*roll) == bounds) {
        return {};
    }
    return map;
}

void Workspace::beginRollPan(RollMap map, const MouseEvent& event) {
    if (roll->isShowing()) {
        roll->grabKeyboardFocus();
    }
    gesture = Gesture::PanRoll;
    panMap = map;
    if (!map.viewport(*roll).contains(event.getPosition())) {
        const auto point = event.position - map.bounds.getPosition().toFloat();
        panRoll(map.seconds(point.x) - roll->visibleTime().getLength() / 2.,
                roundToInt(map.pitches.getEnd() - map.rows(point.y) - roll->visiblePitchRange().getLength() / 2.));
    }
    // Anchor at the clamped position so a drag can leave either edge immediately.
    panStart = roll->visibleTime().getStart();
    panPitch = roll->visiblePitchRange().getStart();
    setMouseCursor(MouseCursor::DraggingHandCursor);
}

void Workspace::panRoll(double seconds, int firstPitch) {
    const auto pitches = panMap.pitches.getUnionWith(roll->visiblePitchRange());
    const int last = pitches.getEnd() - roll->visiblePitchRange().getLength();
    roll->panTo(seconds, jlimit(pitches.getStart(), last, firstPitch));
}

static void paintRollViewport(Graphics& g, Rectangle<int> bounds, Rectangle<int> view, const Theme& palette) {
    if (view == bounds) {
        return;
    }
    const auto box = view.toFloat();
    const float radius = jmin(3.f, box.getWidth() * 0.5f, box.getHeight() * 0.5f);
    Path shade;
    shade.setUsingNonZeroWinding(false);
    shade.addRectangle(bounds.toFloat());
    shade.addRoundedRectangle(box, radius);
    g.setColour(Colours::black.withAlpha(palette.mesa ? 0.16f : 0.32f));
    g.fillPath(shade);
    g.setColour(palette.text.withAlpha(0.6f));
    if (radius <= 1.f) {
        g.fillRoundedRectangle(box, radius);
    } else {
        g.drawRoundedRectangle(box.reduced(0.5f), radius - 0.5f, 1.f);
    }
}

void Workspace::paintClip(Graphics& g, Tree clip, Area area, bool selected) {
    if (!g.clipRegionIntersects(area)) {
        return;
    }
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(area);
    auto track = clip.getParent();
    auto tint = colour(track);
    if ((bool) track["mute"]) {
        tint = tint.withMultipliedSaturation(0.15f);
    }
    const bool linked = clip.hasProperty("patternId");
    const bool related = linked && clip["patternId"] == boundClip["patternId"];
    g.setColour(palette.insetBackground.interpolatedWith(tint, 0.15f));
    g.fillRect(area);
    const bool automation = laneOf(clip) >= 0;
    const bool audio = isAudioClip(clip);
    const int titleHeight = audio ? 19 : midiTitleHeight;
    const bool compact = audio && (area.getHeight() < 38 || area.getWidth() < 40);
    if (!automation && !compact) {
        const auto title = area.withHeight(titleHeight).reduced(1, 1);
        g.setColour(selected ? tint : tint.withAlpha(related ? 0.33f : 0.16f));
        g.fillRect(title);
        paintTexture(g, title);
        g.setColour(tint);
        g.fillRect(title.withHeight(2));
    }
    g.setColour(selected ? palette.text : related ? palette.selectionOutline : palette.border);
    g.drawRect(area.toFloat(), selected ? 1.5f : 1.f);
    if (audio) {
        const double scale = framesPerBeat(clip, session.transportProject()["tempo"]);
        double offset = clip["offsetFrames"];
        if (gesture == Gesture::Left && clip == dragging) {
            offset += (dragValue - original) * scale;
        }
        auto body = area.withTrimmedTop(compact ? 0 : titleHeight).reduced(0, 1);
        waveforms.paint(g, clip, body, tint, offset, scale * span / (timeline.getWidth() - laneStart()),
                AudioPreview::clipStyle(palette.mesa));
        if (compact) {
            return;
        }
    }
    if (automation) {
        paintAutomationPreview(g, clip, area.reduced(4), tint);
        if (!linked) {
            return;
        }
    }
    g.setColour(selected && !automation ? palette.inkOn(tint) : palette.text);
    g.setFont(Theme::boldFont(audio ? 13.f : 12.f));
    auto title = area.withHeight(titleHeight).reduced(6, 0);
    if (linked && title.getWidth() >= 16) {
        paintClipLink(g, { (float) title.getRight() - 7.f, (float) title.getCentreY() });
        title.removeFromRight(19);
    }
    if (automation) {
        return;
    }
    const bool missing = audio && !AudioAsset::from(clip);
    g.drawText((missing ? String("Missing · ") : String()) + clip["name"].toString(), title, Justification::centredLeft);
    const auto& cache = auditionScore.isValid() ? auditionPreviews : previews;
    if (auto it = cache.find(clip["id"]); it != cache.end() && area.getWidth() > 10) {
        const auto bounds = notePreviewBounds(area);
        const auto& phrase = it->second.phrase;
        if ((bool) track["steps"]) {
            StepEditor::paintPreview(g, palette, phrase, bounds);
            return;
        }
        const bool active = selected && clip == boundClip && roll && roll->isVisible() && !phrase.notes.empty();
        const auto range = !active ? Amaranth::MidiPatternMiniMap::pitchRange(phrase, 9, 1)
                : gesture == Gesture::PanRoll ? panMap.pitches : roll->overviewPitches();
        Amaranth::MidiPatternMiniMap::paintNotes(g, phrase, bounds.toFloat(), range,
                tint.interpolatedWith(palette.text, 0.36f), selected ? &*palette.pitches : nullptr);
        if (active) {
            const RollMap map { bounds, range, phrase.durationSeconds };
            paintRollViewport(g, bounds, map.viewport(*roll), palette);
        }
    }
}

void Workspace::mouseDown(const MouseEvent& e) {
    updateHover({}, {});
    if (isShowing()) {
        grabKeyboardFocus();
    }
    if (divider.contains(e.getPosition())) {
        if (e.getNumberOfClicks() == 2) {
            splitRatio = defaultSplit;
            resized();
        } else {
            gesture = Gesture::Split;
            original = mixer.getHeight();
        }
        return;
    }
    if (mixer.contains(e.getPosition()) && mixerDown(e)) {
        return;
    }
    if (masterLane.contains(e.getPosition())) {
        const TrackHeader controls(masterLane.withWidth(laneStart()));
        if (!e.mods.isPopupMenu() && controls.signal.contains(e.getPosition())) {
            selectSignal(-1, TrackHeader::nextSignal(signalMode("master"), e.mods.isShiftDown()));
        } else if (controls.automate.contains(e.getPosition())) {
            auto master = find(session.project(), "master");
            if (master.getChildWithName("effect").isValid()) {
                automate(master, controls.automate);
            }
        }
        return;
    }
    if (!timeline.contains(e.getPosition())) {
        return;
    }
    if (e.y < header + ruler && e.x >= laneStart()) {
        rulerDown(e);
        return;
    }
    if (auditionScore.isValid() && e.x >= laneStart()) {
        return;
    }
    const int index = rowAt(e.y);
    if (e.x >= laneStart() && e.mods.isLeftButtonDown()) {
        if (auto map = rollMapAt(index, e)) {
            beginRollPan(*map, e);
            return;
        }
    }
    const bool additive = e.mods.isShiftDown() && !e.mods.isPopupMenu();
    if (index >= 0 && (e.x < laneStart() || !e.mods.isCommandDown() || e.mods.isPopupMenu())) {
        trackDown(index, trackBounds(index), e);
    }
    if (gesture == Gesture::None && e.x >= laneStart() && !e.mods.isPopupMenu() && e.getNumberOfClicks() == 1) {
        gesture = Gesture::Marquee;
        beforeMarquee = additive ? selection : ClipSelection();
        selection = beforeMarquee;
        repaint(timeline);
    }
}

void Workspace::trackDown(int index, Area row, const MouseEvent& e) {
    auto track = rows[index].track;
    const int controller = rows[index].controller;
    const TrackHeader controls(clipRow(index).withWidth(laneStart()));
    if (controller < 0 && !e.mods.isPopupMenu() && controls.signal.contains(e.getPosition())) {
        selectSignal(index, TrackHeader::nextSignal(signalMode(track["id"]), e.mods.isShiftDown()));
        return;
    }
    if (e.x < laneStart() && boundClip.isValid() && boundClip.getParent() != track) {
        send(object({ { "type", "selectClip" }, { "clipId", "" } }));
    }
    if (e.x < laneStart()) {
        currentTrack = track["id"].toString();
        if (pad.isVisible()) {
            pad.bind(track, boundClip.getParent() == track ? boundClip : Tree());
        }
        layoutMixer();
        repaint();
        if (e.mods.isPopupMenu()) {
            if (track.hasType("master")) {
                automate(track, row.withWidth(laneStart()));
            } else {
                trackMenu(track, e.getPosition());
            }
        } else if (controller >= 0) {
            return;
        } else if (controls.automate.contains(e.getPosition())) {
            automate(track, controls.automate);
        } else if (controls.mute.contains(e.getPosition()) || controls.solo.contains(e.getPosition())) {
            const String key = controls.mute.contains(e.getPosition()) ? "mute" : "solo";
            setMix(track, key, !(bool) track[key]);
        } else if (controls.title.contains(e.getPosition()) && !controls.instrument(track).contains(e.getPosition())) {
            gesture = Gesture::Connect;
            dragging = track;
            connectionPoint = e.getPosition();
        } else if (controls.instrument(track).contains(e.getPosition())) {
            if ((bool) track["room"]) {
                return;
            }
            if ((bool) track["audio"]) {
                choose("createAudioClip");
                return;
            }
            auto slot = instrumentSlot(track);
            if (slot.isValid()) {
                send(object({ { "type", "openPluginEditor" }, { "slotId", slot["id"] } }));
            } else {
                pluginMenu(track, false, e.getPosition());
            }
        }
        return;
    }
    for (auto clip : track) {
        if (!clip.hasType("clip") || laneOf(clip) != controller) {
            continue;
        }
        auto box = clipBounds(clip, clipRow(index));
        if (box.contains(e.getPosition())) {
            if (!selection.count(clip["id"]) || e.mods.isPopupMenu()) {
                selection = { { clip["id"].toString(), clip } };
            }
            selectPrimary(clip);
            repaint(timeline);
            if (e.mods.isPopupMenu()) {
                clipMenu(clip, e.getPosition());
                return;
            }
            dragging = clip;
            const int edge = selection.size() > 1 ? 0 : trimWidth(box);
            if (e.mods.isShiftDown()) {
                gesture = Gesture::Duplicate;
            } else {
                gesture = e.x < box.getX() + edge ? Gesture::Left
                        : e.x >= box.getRight() - edge ? Gesture::Right : Gesture::Move;
            }
            if (gesture == Gesture::Move || gesture == Gesture::Duplicate) {
                placement.prepare(selection, gesture == Gesture::Duplicate);
                original = 0.;
            } else {
                original = (double) clip["startBeat"] + (gesture == Gesture::Right ? (double) clip["lengthBeats"] : 0.);
            }
            dragValue = original;
            return;
        }
    }
    if (e.mods.isPopupMenu() && !(bool) track["audio"]) {
        PopupMenu items;
        const double start = 4 * std::floor(beatAt(e.x) / 4);
        items.addItem(controller < 0 ? "New MIDI clip" : "New automation clip", [this, track, controller, start] {
            insertClip(track, controller, start, newClipLength);
        });
        items.addSubMenu("Automation clip", automationMenu(track, start, newClipLength));
        menu(items, e.getPosition());
    }
}

void Workspace::mouseDrag(const MouseEvent& e) {
    if (gesture == Gesture::PanRoll) {
        const auto delta = e.position - e.mouseDownPosition;
        panRoll(panStart + panMap.seconds(delta.x), panPitch - roundToInt(panMap.rows(delta.y)));
        return;
    }
    if (gesture == Gesture::Split) {
        const int available = getHeight() - header;
        const int height = jlimit(minTracks, available - minRoll - splitHeight,
                (int) original + e.getDistanceFromDragStartY());
        splitRatio = (double) height / available;
        resized();
        return;
    }
    if (gesture == Gesture::Marquee) {
        updateMarquee(e);
        return;
    }
    if (gesture == Gesture::Loop) {
        dragLoop(e);
        return;
    }
    if (gesture == Gesture::Scrub) {
        scrub(e.x);
        return;
    }
    if (gesture == Gesture::None || gesture == Gesture::Bypass) {
        return;
    }
    if (gesture == Gesture::Connect) {
        connectionPoint = e.getPosition();
        repaint(mixer.expanded(20, 0));
        return;
    }
    if (gesture == Gesture::Effect) {
        if (effectDelta || e.getDistanceFromDragStart() >= 4) {
            effectTarget = destination(e.getPosition());
            effectDelta = e.getDistanceFromDragStartX();
            repaint(mixer);
        }
        return;
    }
    if (gesture == Gesture::Gain) {
        dragGain(e);
        repaint(mixer);
        return;
    } else {
        const int threshold = gesture == Gesture::Duplicate ? 4 : 1;
        dragValue = std::abs(e.getDistanceFromDragStartX()) < threshold ? original : snapDrag(e);
    }
    repaint();
}

void Workspace::mouseUp(const MouseEvent& e) {
    if (gesture == Gesture::Loop) {
        commitLoop();
        return;
    }
    if (gesture == Gesture::PanRoll) {
        gesture = Gesture::None;
        repaintRollPreview();
        mouseMove(e);
        return;
    }
    if (gesture == Gesture::Connect) {
        if (e.getDistanceFromDragStart() >= 4) {
            finishConnection(e.getPosition());
        }
        gesture = Gesture::None;
        dragging = {};
        repaint(mixer.expanded(20, 0));
        return;
    }
    if (gesture == Gesture::Effect || gesture == Gesture::Bypass) {
        finishEffect(e);
        gesture = Gesture::None;
        dragging = {};
        effectTarget = -1;
        repaint(mixer);
        return;
    }
    if (gesture == Gesture::Marquee) {
        const int index = rowAt(e.y);
        if (index >= 0 && !e.mods.isShiftDown() && !e.mods.isCommandDown()
                && !e.mouseWasDraggedSinceMouseDown() && e.getDistanceFromDragStart() < 4
                && nextClipBounds(index).contains(e.getMouseDownPosition())
                && nextClipBounds(index).contains(e.getPosition())) {
            const auto& lane = rows[index];
            const double length = appendLength(lane.track, lane.controller, newClipLength);
            insertClip(lane.track, lane.controller, lane.end, length);
            if (span >= length * 2.) {
                firstBeat = jmax(firstBeat, lane.end + length * 2. - span);
            }
        } else if (!selection.count(session.selection())) {
            selectPrimary(marqueePrimary);
        }
        marqueePrimary = {};
        marquee = {};
        beforeMarquee.clear();
    } else if (gesture == Gesture::Move && !e.mouseWasDraggedSinceMouseDown() && dragValue == 0.) {
        selection = { { dragging["id"].toString(), dragging } };
    }
    if (dragValue != original && dragging.isValid() && dragging.isAChildOf(session.project())) {
        finishDrag();
    }
    if (gesture == Gesture::Gain && dragging.getParent() == session.project()) {
        session.audio().previewMix(dragging["id"], dragging["gain"], dragging["pan"]);
    }
    dragging = {};
    gesture = Gesture::None;
    repaint();
}

void Workspace::finishDrag() {
    if (gesture == Gesture::Gain) {
        setMix(dragging, "gain", dragValue);
        return;
    }
    if (gesture == Gesture::Move || gesture == Gesture::Duplicate) {
        moveSelection(dragValue, gesture == Gesture::Duplicate);
        return;
    }
    const double start = dragging["startBeat"];
    const double length = dragging["lengthBeats"];
    const bool trim = gesture == Gesture::Left;
    send(object({ { "type", "resizeClip" }, { "clipId", dragging["id"] },
            { "startBeat", gesture == Gesture::Right ? start : dragValue },
            { "offset", (double) dragging["offset"] + (trim ? dragValue - start : 0) },
            { "lengthBeats", gesture == Gesture::Right ? dragValue - start
                    : length - (trim ? dragValue - start : 0) } }));
}

void Workspace::mouseDoubleClick(const MouseEvent& e) {
    if (gesture == Gesture::PanRoll) {
        return;
    }
    if (e.x < laneStart() || !timeline.contains(e.getPosition()) || e.y < masterLane.getBottom()) {
        return;
    }
    const int index = rowAt(e.y);
    if (index >= 0 && clipRow(index).contains(e.getPosition())) {
        insertClip(rows[index].track, rows[index].controller, 4 * std::floor(beatAt(e.x) / 4), newClipLength);
    }
}

void Workspace::insertClip(Tree track, int controller, double start, double length, var command) {
    if (((bool) track["audio"] || (bool) track["room"]) && controller < trackVolume) {
        return;
    }
    length = appendLength(track, controller, length);
    int count = 0;
    for (auto clip : track) {
        if (clip.hasType("clip") && laneOf(clip) == controller) {
            ++count;
            const double next = clip["startBeat"];
            if (start >= next && start < next + (double) clip["lengthBeats"]) {
                send(object({ { "type", "selectClip" }, { "clipId", clip["id"] } }));
                return;
            }
            if (next > start) {
                length = jmin(length, next - start);
            }
        }
    }
    auto* fields = command.getDynamicObject();
    fields->setProperty("type", controller < 0 ? "createClip" : "createAutomationClip");
    fields->setProperty("trackId", track["id"]);
    fields->setProperty("controller", controller);
    fields->setProperty("startBeat", start);
    fields->setProperty("lengthBeats", length);
    if (controller < 0 && (bool) track["steps"]) {
        fields->setProperty("name", "Beat " + String(count + 1));
    }
    send(command);
}

void Workspace::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (wheel.deltaX == 0.f && wheel.deltaY == 0.f) {
        return;
    }
    updateHover({}, {});
    const auto steps = [&](float delta, float& remainder, float sensitivity = 5.f) {
        if (wheel.isInertial || delta == 0.f) {
            return 0;
        }
        if (!wheel.isSmooth) {
            return delta > 0.f ? -1 : 1;
        }
        if (remainder * delta > 0.f) {
            remainder = 0.f;
        }
        remainder -= delta * sensitivity;
        const int count = (int) remainder;
        remainder -= count;
        return count;
    };
    if (mixer.contains(e.getPosition()) && (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY))) {
        const float delta = wheel.deltaX != 0.f ? wheel.deltaX : wheel.deltaY;
        insertOffset = jlimit(0, maxOffset, insertOffset + steps(delta, stripWheel));
        repaint(mixer);
        return;
    }
    if (timeline.contains(e.getPosition())) {
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
            mouseMagnify(e, std::exp(wheel.deltaY * 2.f));
        } else if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
            const auto dx = e.mods.isShiftDown() && wheel.deltaX == 0 ? wheel.deltaY : wheel.deltaX;
            firstBeat = jmax(0., firstBeat - dx * span);
        } else {
            // JUCE normalizes 512 precise macOS scroll points to one unit.
            constexpr float rowsPerUnit = 12.f;
            const int next = jlimit(0, lastFirstRow, firstRow + steps(wheel.deltaY, rowWheel, rowsPerUnit));
            if (next != firstRow) {
                firstRow = next;
                layoutTrackButtons();
                layoutMixer();
                repaint(timeline);
            }
            return;
        }
    }
    repaint(timeline);
}

}
