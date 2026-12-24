#include "UI/Workspace.h"
#include "Midi/MidiPatternMiniMap.h"

namespace Daw {

using namespace juce;

Colour Workspace::colour(Tree track) const {
    if (track.hasType("master")) {
        return Palette::master;
    }
    const auto custom = track["colour"].toString();
    if (custom.isNotEmpty()) {
        return Colour::fromString(custom).withAlpha(1.f);
    }
    return Palette::tracks[jmax(0, track.getParent().indexOf(track) - 1) % std::size(Palette::tracks)];
}

Tree Workspace::selectedTrack() const {
    return find(session.project(), currentTrack);
}

int Workspace::xAt(double beat) const {
    return left + roundToInt((beat - firstBeat) * (timeline.getWidth() - left) / span);
}

double Workspace::beatAt(int x) const {
    return firstBeat + (x - left) * span / (timeline.getWidth() - left);
}

void Workspace::layoutTimeline() {
    constexpr int automationHeight = 40;
    const int height = timeline.getHeight() - ruler;
    const int extra = ((int) rows.size() - (int) tracks.size()) * automationHeight;
    const int notesHeight = jlimit(50, 92, (height - extra) / jmax(1, (int) tracks.size()));
    int y = 0;
    for (auto& lane : rows) {
        lane.top = y;
        lane.height = lane.controller < 0 ? notesHeight : automationHeight;
        y += lane.height;
    }
    lastFirstRow = 0;
    while (lastFirstRow + 1 < (int) rows.size() && rows[(size_t) lastFirstRow].top + height < y) {
        ++lastFirstRow;
    }
    firstRow = jmin(firstRow, lastFirstRow);
}

Workspace::Area Workspace::trackBounds(int index) const {
    const auto& lane = rows[(size_t) index];
    return timeline.withY(header + ruler + lane.top - rows[(size_t) firstRow].top).withHeight(lane.height);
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
    return { xAt(start) + 2, row.getY() + 3, jmax(3, xAt(end) - xAt(start) - 4), row.getHeight() - 6 };
}

void Workspace::paintTimeline(Graphics& g) {
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(timeline);
    auto top = timeline.withHeight(ruler);
    g.setColour(Palette::insetBackground);
    g.fillRect(timeline);
    g.setColour(Palette::surface);
    g.fillRect(timeline.withWidth(left));
    g.setColour(Palette::rulerSurface);
    g.fillRect(top);
    const int used = rows.empty() ? ruler : trackBounds((int) rows.size() - 1).getBottom() - header;
    if (used < timeline.getHeight()) {
        paintTexture(g, timeline.withTrimmedTop(used));
    }
    g.setColour(Palette::text);
    g.setFont(FontOptions(13.f, Font::bold));
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        paintTrack(g, i, trackBounds(i));
    }
    if (tracks.empty()) {
        g.drawText("Arrangement", top.reduced(12, 0), Justification::centredLeft);
    }
    g.setColour(Palette::border);
    g.fillRect(left - 1, header, 1, timeline.getHeight());
    g.reduceClipRegion(timeline.withTrimmedLeft(left));
    auto root = session.project();
    if ((bool) root["loop"]) {
        g.setColour(Palette::patternAutomation);
        g.fillRect(xAt(root["loopStart"]), header, xAt(root["loopEnd"]) - xAt(root["loopStart"]), 5);
    }
    g.setFont(FontOptions(12.f));
    for (int i = (int) firstBeat / 4; i <= (firstBeat + span) / 4; ++i) {
        const int x = xAt(i * 4);
        g.setColour(i % 4 ? Palette::mutedText : Palette::text);
        if (span <= 112 || i % 4 == 0) {
            g.drawText(String(i + 1), x + 5, header + 3, 40, 26, Justification::centredLeft);
        }
        g.setColour(Palette::strongBorder.withAlpha(i % 4 ? 0.13f : 0.28f));
        g.drawVerticalLine(x, (float) header, (float) timeline.getBottom());
    }
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        for (auto clip : rows[i].track) {
            if (clip.hasType("clip") && laneOf(clip) == rows[i].controller) {
                const auto bounds = clipBounds(clip, trackBounds(i));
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
        g.setColour(Palette::focus.withAlpha(0.15f));
        g.fillRoundedRectangle(box, 7.f);
        g.setColour(Palette::focus.withAlpha(0.95f));
        g.drawRoundedRectangle(box, 7.f, 2.5f);
    }
    const int x = xAt(session.audio().position);
    g.setColour(Colours::white);
    g.drawVerticalLine(x, (float) header, (float) timeline.getBottom());
    Path cursor;
    cursor.addTriangle(x - 5.f, (float) header, x + 5.f, (float) header, (float) x, header + 10.f);
    g.fillPath(cursor);
}

namespace {

String instrumentLabel(Tree instrument) {
    return instrument.getProperty("name", "+ Instrument").toString();
}

constexpr float instrumentFontSize = 13.f;
constexpr int launchWidth = 16;

}

Workspace::Area Workspace::instrumentBounds(Tree track, Area row) const {
    auto instrument = track.getChildWithName("instrument");
    const int text = GlyphArrangement::getStringWidthInt(Font(FontOptions(instrumentFontSize)),
            instrumentLabel(instrument));
    const int width = text + 10 + (instrument.isValid() ? launchWidth : 0);
    return { 8, row.getCentreY(), jmin(width, trackButton(row, 0).getX() - 14), 22 };
}

Workspace::Area Workspace::trackButton(Area row, int index) const {
    return { left - (index == 2 ? 77 : 51), row.getCentreY() - 22 + (index == 1 ? 23 : 0), 23, 21 };
}

void Workspace::mouseMove(const MouseEvent& event) {
    Area target;
    bool automateHover = false;
    if (mixer.contains(event.getPosition())) {
        target = mixerAutomationAt(event.getPosition());
        automateHover = !target.isEmpty();
    } else if (timeline.contains(event.getPosition()) && event.x < left && event.y >= header + ruler) {
        const int index = rowAt(event.y);
        if (index >= 0 && rows[index].controller < 0) {
            auto button = instrumentBounds(rows[index].track, trackBounds(index));
            const auto automation = trackButton(trackBounds(index), 2);
            if (automation.contains(event.getPosition())) {
                target = automation;
                automateHover = true;
            } else if (button.contains(event.getPosition())) {
                target = button;
            }
        }
    }
    if (controlHover != target) {
        repaint(controlHover);
        repaint(target);
        controlHover = target;
        setTooltip(automateHover ? "Automate MIDI controller" : "");
    }
    setMouseCursor(target.isEmpty() ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor);
}

void Workspace::mouseExit(const MouseEvent&) {
    repaint(controlHover);
    controlHover = {};
    setTooltip({});
    setMouseCursor(MouseCursor::NormalCursor);
}

static void automationGlyph(Graphics& g, Point<float> centre) {
    const auto a = centre.translated(-6.f, 3.f);
    const auto b = centre.translated(6.f, -3.f);
    g.drawLine({ a, b }, 1.6f);
    for (const auto point : { a, b }) {
        g.fillEllipse(point.x - 2.f, point.y - 2.f, 4.f, 4.f);
    }
}

void Workspace::paintAutomate(Graphics& g, Area button, Colour tint) {
    g.setColour(button == controlHover ? tint.withAlpha(0.22f) : Palette::raisedSurface);
    g.fillRoundedRectangle(button.toFloat(), 3.f);
    g.setColour(button == controlHover ? Palette::text : tint);
    automationGlyph(g, button.toFloat().getCentre());
}

void Workspace::paintTrack(Graphics& g, int index, Area row) {
    const auto& lane = rows[index];
    auto track = lane.track;
    auto tint = colour(track);
    const bool selected = currentTrack == track["id"].toString();
    g.setColour(selected ? Palette::raisedSurface : Palette::insetBackground);
    g.fillRect(row.withTrimmedBottom(1));
    g.setColour(selected ? Palette::surface.interpolatedWith(tint, 0.15f) : Palette::surface);
    g.fillRect(row.withWidth(left).withTrimmedBottom(1));
    if (track.getParent().indexOf(track) % 2 == 0) {
        g.setColour(Palette::text.withAlpha(0.037f));
        g.fillRect(row.withTrimmedBottom(1));
    }
    paintTexture(g, row.withTrimmedBottom(1));
    if (lane.controller >= 0) {
        g.setColour(Palette::canvasBackground.withAlpha(0.38f));
        g.fillRect(row);
        g.setColour(tint);
        g.fillRect(row.withWidth(4).withTrimmedBottom(1));
        auto label = row.withWidth(left).reduced(13, 0);
        automationGlyph(g, { 21.f, (float) label.getCentreY() });
        g.setFont(FontOptions(12.f));
        g.drawText(controllerName(lane.controller), label.withTrimmedLeft(26), Justification::centredLeft);
        return;
    }
    g.setColour(tint);
    g.fillRect(row.withWidth(4).withTrimmedBottom(1));
    g.setColour(Palette::text);
    g.setFont(FontOptions(15.f, Font::bold));
    const auto automateButton = trackButton(row, 2);
    g.drawText(track["name"].toString(), 13, row.getCentreY() - 21, automateButton.getX() - 18, 20,
            Justification::centredLeft);
    paintAutomate(g, automateButton, tint);
    auto instrument = track.getChildWithName("instrument");
    const auto slot = instrumentBounds(track, row);
    if (slot == controlHover) {
        g.setColour(Palette::canvasBackground.interpolatedWith(tint, 0.24f));
        g.fillRoundedRectangle(slot.toFloat(), 4.f);
        g.setColour(tint.withAlpha(0.75f));
        g.drawRoundedRectangle(slot.toFloat().reduced(0.5f), 4.f, 1.f);
    }
    g.setColour(instrument.isValid() && !session.audio().plugin(instrument["id"]) ? Palette::destructive : tint);
    auto label = slot.reduced(5, 0);
    if (instrument.isValid()) {
        static const auto launch = Drawable::parseSVGPath("M1 9 L9 1 M2 1 H9 V8");
        const auto icon = label.removeFromRight(launchWidth);
        g.strokePath(launch, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded),
                AffineTransform::translation((float) icon.getRight() - 10.f, (float) icon.getCentreY() - 5.f));
    }
    g.setFont(FontOptions(instrumentFontSize));
    g.drawText(instrumentLabel(instrument), label, Justification::centredLeft);
    g.setFont(FontOptions(12.f));
    for (int i = 0; i < 2; ++i) {
        auto button = trackButton(row, i);
        const bool active = track[i ? "solo" : "mute"];
        g.setColour(active ? Palette::areaSelection : Palette::raisedSurface.brighter(0.05f));
        g.fillRoundedRectangle(button.toFloat(), 3.f);
        g.setColour(Palette::text);
        g.drawText(i ? "S" : "M", button, Justification::centred);
    }
    meter(g, track, { left - 17, row.getY() + 9, 8, row.getHeight() - 18 });
}

void Workspace::paintClip(Graphics& g, Tree clip, Area area, bool selected) {
    if (!area.intersects(timeline)) {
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
    g.setColour(Palette::canvasBackground.interpolatedWith(tint, selected ? 0.46f : 0.24f));
    g.fillRoundedRectangle(area.toFloat(), 4);
    if (laneOf(clip) >= 0) {
        g.setColour(selected ? Colours::white : tint.withAlpha(related ? 0.95f : 0.55f));
        g.drawRoundedRectangle(area.toFloat().reduced(0.75f), 4, selected ? 1.5f : 1.f);
        if (auto it = previews.find(clip["id"]); it != previews.end() && area.getWidth() > 10) {
            Amaranth::MidiPatternMiniMap::paintControls(g, it->second.phrase, area.reduced(4, 4).toFloat(), laneOf(clip));
        }
        if (!linked) {
            return;
        }
    } else {
        g.setColour(selected ? tint : tint.withAlpha(related ? 0.36f : 0.15f));
        g.fillRect(area.withHeight(19).reduced(1, 1));
    }
    g.setColour(selected ? Palette::canvasBackground : tint.brighter(0.25f));
    g.setFont(FontOptions(13.f, Font::bold));
    auto title = area.withHeight(19).reduced(6, 0);
    if (linked && title.getWidth() >= 16) {
        static const auto chain = Drawable::parseSVGPath(
                "M5 3 H3.5 A3.5 3.5 0 0 0 3.5 10 H5 M9 3 H10.5 A3.5 3.5 0 0 1 10.5 10 H9 M4 6.5 H10");
        g.strokePath(chain, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded),
                AffineTransform::translation((float) title.getRight() - 14.f, (float) title.getY() + 3.f));
        title.removeFromRight(19);
    }
    if (laneOf(clip) >= 0) {
        return;
    }
    g.drawText(clip["name"].toString(), title, Justification::centredLeft);
    g.setColour(selected ? Colours::white : tint.withAlpha(0.65f));
    g.drawRoundedRectangle(area.toFloat().reduced(0.75f), 4, selected ? 1.5f : 1.f);
    if (auto it = previews.find(clip["id"]); it != previews.end() && area.getWidth() > 10) {
        auto bounds = area.withTrimmedTop(19).reduced(4, 4);
        auto range = Amaranth::MidiPatternMiniMap::pitchRange(it->second.phrase, 9, 1);
        Amaranth::MidiPatternMiniMap::paintNotes(g, it->second.phrase, bounds.toFloat(), range, selected ? Colours::white : tint);
    }
}

void Workspace::scrub(int x) {
    const auto beat = beatAt(jlimit(left, timeline.getRight(), x));
    send(object({ { "type", "seek" }, { "beat", beat } }));
    repaint(timeline);
}

void Workspace::mouseDown(const MouseEvent& e) {
    if (isShowing()) {
        grabKeyboardFocus();
    }
    if (mixer.contains(e.getPosition())) {
        mixerDown(e.getPosition(), e.mods.isPopupMenu());
        return;
    }
    if (!timeline.contains(e.getPosition())) {
        return;
    }
    if (e.y < header + ruler && e.x >= left) {
        gesture = Gesture::Scrub;
        scrub(e.x);
        return;
    }
    const int index = rowAt(e.y);
    const bool additive = e.mods.isShiftDown() && !e.mods.isPopupMenu();
    if (index >= 0 && (e.x < left || !e.mods.isCommandDown() || e.mods.isPopupMenu())) {
        trackDown(index, trackBounds(index), e);
    }
    if (gesture == Gesture::None && e.x >= left && !e.mods.isPopupMenu() && e.getNumberOfClicks() == 1) {
        gesture = Gesture::Marquee;
        beforeMarquee = additive ? selection : ClipSelection();
        selection = beforeMarquee;
        repaint(timeline);
    }
}

void Workspace::trackDown(int index, Area row, const MouseEvent& e) {
    auto track = rows[index].track;
    const int controller = rows[index].controller;
    if (e.x < left && boundClip.isValid() && boundClip.getParent() != track) {
        send(object({ { "type", "selectClip" }, { "clipId", "" } }));
    }
    if (e.x < left) {
        currentTrack = track["id"].toString();
        layoutMixer();
        repaint();
        if (e.mods.isPopupMenu()) {
            trackMenu(track, e.getPosition());
        } else if (controller >= 0) {
            return;
        } else if (trackButton(row, 2).contains(e.getPosition())) {
            automate(track, trackButton(row, 2));
        } else if (trackButton(row, 0).contains(e.getPosition()) || trackButton(row, 1).contains(e.getPosition())) {
            const String key = trackButton(row, 0).contains(e.getPosition()) ? "mute" : "solo";
            setMix(track, key, !(bool) track[key]);
        } else if (instrumentBounds(track, row).contains(e.getPosition())) {
            auto slot = track.getChildWithName("instrument");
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
        auto box = clipBounds(clip, row);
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
            const int edge = selection.size() > 1 ? 0 : jmin(6, box.getWidth() / 4);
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
    if (e.mods.isPopupMenu()) {
        PopupMenu items;
        const double start = 4 * std::floor(beatAt(e.x) / 4);
        items.addItem(controller < 0 ? "New MIDI clip" : "New automation clip", [this, track, controller, start] {
            insertClip(track, controller, start, 16.);
        });
        items.addSubMenu("Automation clip", automationMenu(track, start, 16.));
        menu(items, e.getPosition());
    }
}

void Workspace::mouseDrag(const MouseEvent& e) {
    if (gesture == Gesture::Marquee) {
        updateMarquee(e);
        return;
    }
    if (gesture == Gesture::Scrub) {
        scrub(e.x);
        return;
    }
    if (gesture == Gesture::None) {
        return;
    }
    if (gesture == Gesture::Gain || gesture == Gesture::Pan) {
        const double delta = gesture == Gesture::Pan ? e.getDistanceFromDragStartX() : -e.getDistanceFromDragStartY();
        double scale = gesture == Gesture::Pan ? 0.01 : 0.2;
        dragValue = original + delta * scale * (e.mods.isShiftDown() ? 0.1 : 1.0);
        dragValue = gesture == Gesture::Pan ? jlimit(-1., 1., dragValue) : jlimit(-60., 6., dragValue);
        if (dragging.getParent() == session.project()) {
            session.audio().previewMix(dragging["id"],
                    gesture == Gesture::Gain ? (float) dragValue : (float) dragging["gain"],
                    gesture == Gesture::Pan ? (float) dragValue : (float) dragging["pan"]);
        }
    } else {
        const int threshold = gesture == Gesture::Duplicate ? 4 : 1;
        dragValue = std::abs(e.getDistanceFromDragStartX()) < threshold ? original : snapDrag(e);
    }
    repaint();
}

void Workspace::mouseUp(const MouseEvent& e) {
    if (gesture == Gesture::Marquee) {
        if (!selection.count(session.selection())) {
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
    if ((gesture == Gesture::Gain || gesture == Gesture::Pan) && dragging.getParent() == session.project()) {
        session.audio().previewMix(dragging["id"], dragging["gain"], dragging["pan"]);
    }
    dragging = {};
    gesture = Gesture::None;
    repaint();
}

void Workspace::finishDrag() {
    if (gesture == Gesture::Gain || gesture == Gesture::Pan) {
        setMix(dragging, gesture == Gesture::Gain ? "gain" : "pan", dragValue);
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
    if (e.x < left || !timeline.contains(e.getPosition()) || e.y < header + ruler) {
        return;
    }
    const int index = rowAt(e.y);
    if (index >= 0) {
        insertClip(rows[index].track, rows[index].controller, 4 * std::floor(beatAt(e.x) / 4), 16.);
    }
}

void Workspace::insertClip(Tree track, int controller, double start, double length) {
    for (auto clip : track) {
        if (clip.hasType("clip") && laneOf(clip) == controller) {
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
    send(object({ { "type", controller < 0 ? "createClip" : "createAutomationClip" },
            { "trackId", track["id"] }, { "controller", controller },
            { "startBeat", start }, { "lengthBeats", length } }));
}

void Workspace::zoomTimeline(double factor, double anchor) {
    if (factor > 0.) {
        const double previous = span;
        span = jlimit(2., 512., span / factor);
        firstBeat = jmax(0., firstBeat + (previous - span) * jlimit(0., 1., anchor));
        repaint();
    }
}

void Workspace::mouseMagnify(const MouseEvent& e, float factor) {
    if (timeline.contains(e.getPosition())) {
        zoomTimeline(factor, (e.position.x - left) / (timeline.getWidth() - left));
    }
}

void Workspace::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    const int delta = wheel.deltaY > 0 ? -1 : 1;
    if (mixer.contains(e.getPosition())) {
        if (e.mods.isShiftDown()) {
            firstStrip = jlimit(0, jmax(0, (int) tracks.size() - 1), firstStrip + delta);
        } else {
            insertOffset = jmax(0, insertOffset + delta);
        }
        layoutMixer();
    } else if (timeline.contains(e.getPosition())) {
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
            mouseMagnify(e, std::exp(wheel.deltaY * 2.f));
        } else if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
            const auto dx = e.mods.isShiftDown() && wheel.deltaX == 0 ? wheel.deltaY : wheel.deltaX;
            firstBeat = jmax(0., firstBeat - dx * span);
        } else {
            firstRow = jlimit(0, lastFirstRow, firstRow + delta);
        }
    }
    repaint();
}

}
