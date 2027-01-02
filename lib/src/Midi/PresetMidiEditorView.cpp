#include <algorithm>
#include <cmath>

#include "Midi/PresetMidiEditor.h"
#include "Midi/NoteTools.h"
#include "Midi/CanvasChromePalette.h"
#include "Midi/MidiPatternMiniMap.h"
#include "Midi/PlaybackCursor.h"
#include "Midi/VectorKey.h"

#include "Midi/ControlCurveView.h"

namespace Amaranth {

using namespace juce;

void MidiEditorPalette::paintDivider(Graphics& g, Rectangle<int> strip, int centreX, DividerStyle style, bool active) const {
    const bool lane = style == DividerStyle::Lane;
    if (lane) {
        g.setColour(active ? raisedSurface.interpolatedWith(divider, .25f) : raisedSurface);
        g.fillRect(strip);
    }
    g.setColour(divider);
    g.fillRect(lane ? strip.withHeight(1) : strip);
    g.setColour(active ? text : dividerGrip);
    g.fillRoundedRectangle(Rectangle<int>(44, 2).withCentre({ centreX, strip.getCentreY() }).toFloat(), 1.f);
}

void PresetMidiEditor::SnapToggle::paintButton(Graphics& graphics, bool highlighted, bool down) {
    const bool enabled = getToggleState();
    const Rectangle<float> track(2.f, 7.f, 28.f, 14.f);
    graphics.setColour(enabled ? CanvasChromePalette::focus.withAlpha(down ? 0.7f : 0.9f)
            : CanvasChromePalette::border.brighter(highlighted ? 0.15f : 0.f));
    graphics.fillRoundedRectangle(track, 7.f);
    graphics.setColour(CanvasChromePalette::text);
    graphics.fillEllipse(enabled ? 18.f : 4.f, 9.f, 10.f, 10.f);
    graphics.setFont(FontOptions(12.f));
    graphics.drawText("Snap 1/16", 38, 0, getWidth() - 38, getHeight(),
            Justification::centredLeft);
}

Rectangle<float> PresetMidiEditor::miniMap() const {
    const float width = (float) getWidth() - PianoRollGrid::keyboardWidth - 16.f;
    return { PianoRollGrid::keyboardWidth, tools ? (float) tools->height() : 44.f, width, fixedClip ? 0.f : 32.f };
}

Rectangle<float> PresetMidiEditor::playbackRuler() const {
    const auto map = miniMap();
    return { map.getX(), map.getBottom(), map.getWidth(), 24.f };
}

int PresetMidiEditor::velocityHeight() const {
    return fixedClip && !showControllers ? jlimit(48, 96, getHeight() / 5) : 48;
}

Rectangle<float> PresetMidiEditor::noteGrid() const {
    const auto ruler = playbackRuler();
    const auto grid = ruler.withY(ruler.getBottom());
    if (automationOnly) {
        return grid.withHeight(0.f);
    }
    if (tools && tools->expressionMode()) {
        return grid.withHeight(tools->lane.noteHeight(getHeight() - grid.getY()));
    }
    const float velocitySpace = showVelocity ? velocityHeight() + laneGap : 0;
    const float available = (float) getHeight() - grid.getY() - velocitySpace - laneGap;
    if (!showControllers) {
        return grid.withHeight(jmax(0.f, available));
    }
    const float bodyHeight = jmax(fixedClip ? 180.f : 240.f, available - laneGap);
    const float laneHeight = (float) controllerStride * (float) controllers.size() - laneGap;
    const float automationHeight = jmin(jmax((float) controllerHeight, laneHeight), bodyHeight * 0.4f);
    return grid.withHeight(jmax(fixedClip ? 96.f : 180.f, bodyHeight - automationHeight));
}

Rectangle<float> PresetMidiEditor::pitchRow(int pitch) const {
    return PianoRollGrid { noteGrid(), visiblePitchRange() }.pitchRow(pitch);
}

Rectangle<float> PianoRollGrid::pitchRow(int pitch) const {
    const float height = grid.getHeight() / (float) pitches.getLength();
    return { grid.getX(), grid.getY() + height * (float) (pitches.getEnd() - 1 - pitch),
            grid.getWidth(), height };
}

Rectangle<float> PresetMidiEditor::velocityGrid() const {
    const auto grid = noteGrid();
    if ((!showVelocity || (tools && tools->expressionMode())) && !automationOnly) {
        return { grid.getX(), grid.getBottom(), grid.getWidth(), 0.f };
    }
    return { grid.getX(), grid.getBottom() + laneGap, grid.getWidth(), automationOnly ? 0.f : (float) velocityHeight() };
}

Rectangle<float> PresetMidiEditor::automationBounds() const {
    if (!automationOnly && tools && tools->expressionMode()) {
        return tools->lane.focusedController() >= 0 ? tools->lane.plot() : Rectangle<float>();
    }
    if (!showControllers && !automationOnly) {
        return velocityGrid().withTop(velocityGrid().getBottom());
    }
    const float top = velocityGrid().getBottom() + laneGap;
    return { noteGrid().getX(), top, noteGrid().getWidth(),
            jmax(0.f, (float) getHeight() - laneGap - top) };
}

Rectangle<float> PresetMidiEditor::controlGrid() const {
    return controlGrid(controllers.front());
}

Rectangle<float> PresetMidiEditor::controlGrid(int controller) const {
    if (!automationOnly && tools && tools->expressionMode()) {
        return controller == tools->lane.focusedController() ? automationBounds() : Rectangle<float>();
    }
    const auto lane = std::find(controllers.begin(), controllers.end(), controller);
    if (lane == controllers.end() || (!showControllers && !automationOnly)) {
        return {};
    }
    if (automationOnly) {
        return automationBounds();
    }
    const float offset = (float) controllerStride * (float) std::distance(controllers.begin(), lane)
            - (float) automationScroll.getCurrentRangeStart();
    return { noteGrid().getX(), automationBounds().getY() + offset,
            noteGrid().getWidth(), (float) controllerHeight };
}

int PresetMidiEditor::pitchAt(float y) const {
    const auto grid = noteGrid();
    const int row = jlimit(0, visiblePitches - 1,
            (int) ((y - grid.getY()) * (float) visiblePitches / grid.getHeight()));
    return lowestPitch() + visiblePitches - 1 - row;
}

int PresetMidiEditor::velocityAt(float y) const {
    return jlimit(1, 127, roundToInt(127.f
            * (velocityGrid().getBottom() - y) / velocityGrid().getHeight()));
}

double PresetMidiEditor::visibleDuration() const {
    return fixedClip ? jmin(timelineDuration(), gridStep() * viewSteps) : gridStep() * 16;
}

double PresetMidiEditor::timelineDuration() const {
    return automationOnly ? jmax(sequence.durationSeconds, automationLimit) : sequence.durationSeconds;
}

double PresetMidiEditor::durationLimit() const {
    return fixedClip ? timelineDuration() : PresetMidiSequence::maximumDurationSeconds;
}

int PresetMidiEditor::firstGridStep() const {
    return (int) std::ceil(timeOffsetSteps);
}

int PresetMidiEditor::lastGridStep() const {
    return (int) std::floor(timeOffsetSteps + visibleDuration() / gridStep() + 1.e-8);
}

double PresetMidiEditor::gridStep() const {
    return 60.0 / sequence.tempoBpm / 4.0;
}

double PresetMidiEditor::timeOffset() const {
    return (double) timeOffsetSteps * gridStep();
}

int PresetMidiEditor::maximumTimeOffsetSteps() const {
    const double end = jmin(durationLimit(),
            jmax(sequence.durationSeconds, contentEndSeconds + visibleDuration() * 2.0));
    return timeOffsetLimit(end);
}

int PresetMidiEditor::timeOffsetLimit(double endSeconds) const {
    return jmax(0, (int) std::ceil(
            (endSeconds - visibleDuration()) / gridStep()));
}

double PresetMidiEditor::timeAt(float x) const {
    const double time = rawTimeAt(x);
    return snapButton.getToggleState()
            ? jlimit(0.0, durationLimit(),
                    std::round(time / gridStep()) * gridStep()) : time;
}

double PresetMidiEditor::noteTimeAt(float x) const {
    if (fixedClip && snapButton.getToggleState()) {
        return std::floor(rawTimeAt(x) / gridStep() + 1.e-8) * gridStep();
    }
    return timeAt(x);
}

double PresetMidiEditor::rawTimeAt(float x) const {
    const auto grid = noteGrid();
    const float proportion = (x - grid.getX()) / grid.getWidth();
    return jlimit(0.0, durationLimit(),
            timeOffset() + proportion * visibleDuration());
}

float PresetMidiEditor::xForTime(double time) const {
    return noteGrid().getX() + noteGrid().getWidth()
            * (float) ((time - timeOffset()) / visibleDuration());
}

Range<int> PresetMidiEditor::overviewPitches() const {
    if (!fixedClip) {
        return MidiPatternMiniMap::pitchRange(sequence, 48, 12);
    }
    // Keep the notes stationary as the viewport shrinks, even for a single pitch.
    const int span = pitchSpan(defaultRowHeight);
    const int centre = (notePitches.getStart() + notePitches.getEnd()) / 2;
    const int first = jlimit(0, 128 - span, centre - span / 2);
    const auto home = Range<int>::withStartAndLength(first, span);
    return home.getUnionWith(notePitches).getUnionWith(visiblePitchRange());
}

void PresetMidiEditor::paint(Graphics& graphics) {
    graphics.fillAll(palette.dockSurface);
    if (!fixedClip) {
        paintMiniMap(graphics);
    }
    graphics.setColour(palette.mutedText);
    graphics.setFont(FontOptions(10.f));
    const auto ruler = playbackRuler();
    for (int step = firstGridStep(); step <= lastGridStep(); ++step) {
        const int x = roundToInt(xForTime(step * gridStep()));
        const bool beatTick = step % 4 == 0;
        graphics.setColour(palette.mutedText.withAlpha(beatTick ? 0.9f : 0.55f));
        graphics.drawVerticalLine(x, ruler.getBottom() - (beatTick ? 7.f : 4.f),
                ruler.getBottom());
        if (beatTick && (step % 16 == 0 || noteGrid().getWidth() * gridStep() * 4 / visibleDuration() >= 36)) {
            const int beat = step / 4;
            graphics.drawText(String(beat / 4 + 1) + "." + String(beat % 4 + 1),
                    x - (step == lastGridStep() ? 25 : 8), roundToInt(ruler.getY()), 32, 17,
                    Justification::centredLeft);
        }
    }
    if (automationOnly) {
        paintModulation(graphics);
        paintPlaybackCursor(graphics);
        return;
    }
    if (!noteGrid().isEmpty()) {
        paintNoteGrid(graphics);
        paintNotes(graphics);
    }
    if (tools) {
        tools->paint(graphics);
    }
    if (selectionBox.has_value()) {
        graphics.setColour(palette.focus.withAlpha(0.15f));
        graphics.fillRect(*selectionBox);
        graphics.setColour(palette.focus);
        graphics.drawRect(*selectionBox, 1.f);
    }
    if (showVelocity && !(tools && tools->expressionMode())) {
        paintVelocity(graphics);
    }
    if (tools && tools->expressionMode() ? tools->lane.focusedController() >= 0 : showControllers) {
        paintModulation(graphics);
    }
    if (isEnabled()) {
        paintPlaybackCursor(graphics);
    }
}

void PresetMidiEditor::paintMiniMap(Graphics& graphics) const {
    const auto map = miniMap();
    const auto pitches = overviewPitches();
    graphics.setColour(palette.raisedSurface.withAlpha(0.55f));
    graphics.fillRect(map);
    MidiPatternMiniMap::paintNotes(graphics, sequence, map.reduced(0.f, 4.f), pitches);
}

static constexpr float pitchStripeInset = 5.f;
static constexpr float keyUnderlay = 3.f;

void PianoRollGrid::paintKeyboard(Graphics& graphics, const MidiEditorPalette& palette,
        const VectorKeyPainter& keyPainter, int auditionPitch) const {
    Graphics::ScopedSaveState keys(graphics);
    const float inset = palette.pitches ? pitchStripeInset : 2.f;
    const Rectangle<float> keyboard(grid.getX() - keyboardWidth, grid.getY(), keyboardWidth - inset, grid.getHeight());
    if (!graphics.reduceClipRegion(keyboard.getSmallestIntegerContainer())) {
        return;
    }
    graphics.setColour(palette.restingControlSurface);
    graphics.fillRect(palette.pitches ? keyboard.withTrimmedRight(keyUnderlay) : keyboard);
    const float accidentalLength = keyboard.getWidth() * VectorKeyPainter::accidentalLength(palette.rollKeys);

    // Anchor each octave to the grid, keeping the same shoulder widths as the strips.
    const float rowHeight = pitchRow(0).getHeight();
    const float keyWidth = rowHeight * 12.f / 7.f;
    const auto keyBounds = [&](int pitch) {
        const auto position = VectorKeyPainter::stripPosition(pitch, keyWidth);
        const float bottom = grid.getY() + pitches.getEnd() * rowHeight - position.getStart();
        const bool accidental = MidiMessage::isMidiNoteBlack(pitch);
        return Rectangle<float>(keyboard.getX(), bottom - position.getLength(),
                accidental ? accidentalLength : keyboard.getWidth(), position.getLength());
    };
    for (bool black : { false, true }) {
        for (int pitch = jmax(0, pitches.getStart() - 1); pitch <= jmin(127, pitches.getEnd()); ++pitch) {
            if (MidiMessage::isMidiNoteBlack(pitch) != black) {
                continue;
            }
            const auto cutouts = VectorKeyPainter::cutoutsFor(pitch, 0, 127, keyBounds);
            keyPainter.paint(graphics, keyBounds(pitch), palette.rollKeys, pitch,
                    { pitch == auditionPitch }, 3, true, cutouts);
        }
    }
}

void PianoRollGrid::paint(Graphics& graphics, const MidiEditorPalette& palette,
        const VectorKeyPainter& keyPainter, int auditionPitch) const {
    graphics.setColour(palette.raisedSurface);
    graphics.fillRect(grid);
    for (int pitch = pitches.getEnd() - 1; pitch >= pitches.getStart(); --pitch) {
        const auto area = pitchRow(pitch);
        const float y = area.getY();
        const bool black = MidiMessage::isMidiNoteBlack(pitch);
        if (palette.pitches) {
            const auto base = black ? palette.canvasBackground : palette.raisedSurface;
            const auto tint = (*palette.pitches)[pitch % 12];
            graphics.setColour(tint);
            // Continue the pitch stripe behind the rounded tips of the keys.
            graphics.fillRect(area.withX(grid.getX() - pitchStripeInset - keyUnderlay).withRight(grid.getX() - 1.f));
            const float amount = pitch % 12 == 0 ? 0.22f : pitch % 12 == 7 ? 0.17f : 0.085f;
            graphics.setColour(base.interpolatedWith(tint, amount));
        } else {
            graphics.setColour(black ? palette.canvasBackground.withAlpha(0.55f)
                    : palette.grid.withAlpha(0.025f));
        }
        graphics.fillRect(area);
        graphics.setColour(palette.grid.withAlpha(0.035f));
        graphics.drawHorizontalLine(roundToInt(y), grid.getX(), grid.getRight());
    }
    paintKeyboard(graphics, palette, keyPainter, auditionPitch);
}

void PresetMidiEditor::paintNoteGrid(Graphics& graphics) const {
    const auto grid = noteGrid();
    PianoRollGrid { grid, visiblePitchRange() }.paint(graphics, palette, keyPainter, auditionPitch);
    for (int step = firstGridStep(); step <= lastGridStep(); ++step) {
        const float x = xForTime(step * gridStep());
        graphics.setColour(palette.grid.withAlpha(
                step % 16 == 0 ? 0.3f
                        : (step % 4 == 0 ? 0.2f : 0.055f)));
        graphics.drawVerticalLine(roundToInt(x), grid.getY(), grid.getBottom());
    }
}

Colour PresetMidiEditor::noteTint(int pitch) const {
    return palette.pitches ? (*palette.pitches)[pitch % 12] : noteColour;
}

void PianoRollNote::fill(Graphics& g, Colour colour) const {
    g.setColour(colour);
    g.fillRoundedRectangle(bounds, 2.f);
}

void PianoRollNote::paintEdge(Graphics& g, const MidiEditorPalette& palette) const {
    outline(g, palette.canvasBackground.withAlpha(.92f), palette.pitches ? .75f : 1.25f);
}

void PianoRollNote::outline(Graphics& g, Colour colour, float thickness) const {
    g.setColour(colour);
    g.drawRoundedRectangle(bounds, 2.f, thickness);
}

void PianoRollNote::paintPitchLabel(Graphics& g, int pitch, Colour ink) const {
    if (bounds.getHeight() < minimumLabelHeight || bounds.getWidth() < 25.f) {
        return;
    }
    const auto label = MidiMessage::getMidiNoteName(pitch, true, true, 3);
    const Font font(FontOptions(jmin(11.f, bounds.getHeight() + 1.f), Font::bold));
    if (GlyphArrangement::getStringWidthInt(font, label) + 7 > bounds.getWidth()) {
        return;
    }
    g.setFont(font);
    g.setColour(ink);
    g.drawText(label, bounds.reduced(3.f, 0.f), Justification::centredLeft, false);
}

void PresetMidiEditor::paintNotes(Graphics& graphics) const {
    const auto grid = noteGrid();
    const float rowHeight = grid.getHeight() / (float) visiblePitches;
    Graphics::ScopedSaveState saveState(graphics);
    graphics.reduceClipRegion(grid.getSmallestIntegerContainer());
    const float inset = palette.pitches ? 0.5f : 1.5f;
    // Draw edges after every fill so a later, longer note cannot hide a shorter one.
    for (size_t index = 0; index < sequence.notes.size(); ++index) {
        const auto& note = sequence.notes[index];
        if (!note.expression.empty()) {
            continue;
        }
        const PianoRollNote bar { noteBounds(note).reduced(0.f, inset) };
        if (graphics.clipRegionIntersects(bar.bounds.getSmallestIntegerContainer())) {
            const bool focus = tools && tools->expressionMode() && selectedNote == (int) index;
            const auto tint = focus ? palette.patternAutomation : noteTint(note.pitch);
            const bool selected = isNoteSelected((int) index);
            const float alpha = tools && tools->expressionMode() && !focus
                    ? (selected ? .75f : .36f) : selected ? 1.f : fixedClip ? .9f : .77f;
            bar.fill(graphics, tint.withAlpha(alpha));
            if (palette.pitches) {
                bar.paintPitchLabel(graphics, note.pitch, palette.canvasBackground.withAlpha(0.73f));
            }
        }
    }
    for (size_t index = 0; index < sequence.notes.size(); ++index) {
        if (!sequence.notes[index].expression.empty()) {
            continue;
        }
        const PianoRollNote bar { noteBounds(sequence.notes[index]).reduced(0.f, inset) };
        if (!graphics.clipRegionIntersects(bar.bounds.expanded(1.f).getSmallestIntegerContainer())) {
            continue;
        }
        const float x = bar.bounds.getX();
        const float right = bar.bounds.getRight();
        const float y = bar.bounds.getY() - inset;
        bar.paintEdge(graphics, palette);
        if (isNoteSelected((int) index)) {
            bar.outline(graphics, tools ? palette.grid : palette.grid.withAlpha(.9f), tools ? 2.f : 1.f);
            if (right - x >= 8.f && right >= grid.getX() && right <= grid.getRight()) {
                graphics.setColour(palette.canvasBackground.withAlpha(0.9f));
                graphics.drawVerticalLine(roundToInt(right - 5.f),
                        y + 3.f, y + rowHeight - 3.f);
                graphics.drawVerticalLine(roundToInt(right - 3.f),
                        y + 3.f, y + rowHeight - 3.f);
            }
        }
        if (x < grid.getX()) {
            graphics.setColour(palette.grid.withAlpha(0.85f));
            graphics.drawLine(grid.getX() + 3.f, y + rowHeight * 0.5f,
                    grid.getX() + 8.f, y + rowHeight * 0.5f, 1.f);
        }
    }
}

void PresetMidiEditor::paintVelocity(Graphics& graphics) const {
    const auto grid = velocityGrid();
    paintLaneGrid(graphics, grid, Lane::Velocity);
    Graphics::ScopedSaveState saveState(graphics);
    graphics.reduceClipRegion(grid.getSmallestIntegerContainer());
    for (size_t index = 0; index < sequence.notes.size(); ++index) {
        const auto& note = sequence.notes[index];
        const float x = tools ? tools->velocityX(index) : xForTime(note.startSeconds);
        const float height = grid.getHeight() * note.velocity / 127.f;
        graphics.setColour(noteTint(note.pitch).withAlpha(
                isNoteSelected((int) index) ? 0.96f : 0.54f));
        graphics.fillRect(Rectangle<float>(x - 1.f, grid.getBottom() - height, 2.f, height));
        graphics.setColour(isNoteSelected((int) index) ? palette.text
                : noteTint(note.pitch));
        graphics.fillRect(Rectangle<float>(x - 2.5f, grid.getBottom() - height, 5.f, 2.f));
    }
    paintLaneLabel(graphics, grid, "Velocity");
}

void PresetMidiEditor::paintLaneGrid(Graphics& graphics, Rectangle<float> grid, Lane lane) const {
    graphics.setColour(palette.raisedSurface.withAlpha(0.55f));
    graphics.fillRect(grid);
    graphics.setFont(FontOptions(10.f));
    graphics.setColour(palette.mutedText);
    graphics.drawText("127", 52, roundToInt(grid.getY()), 24, 12, Justification::centredRight);
    graphics.drawText("0", 52, roundToInt(grid.getBottom()) - 12, 24, 12,
            Justification::centredRight);

    const bool fine = lane == Lane::Automation && fixedClip;
    const auto subdivide = [fine](int interval, int minimum, double pixelsPerUnit) {
        constexpr double minimumSpacing = 12.;
        while (fine && interval > minimum && pixelsPerUnit * (interval / 2) >= minimumSpacing) {
            interval /= 2;
        }
        return interval;
    };
    const int valueStep = subdivide(64, 8, grid.getHeight() / 127.);
    for (int value = 0; value <= 128; value += valueStep) {
        const int level = jmin(value, 127);
        const float y = grid.getBottom() - grid.getHeight() * (float) level / 127.f;
        const float alpha = value % 64 == 0 ? 0.11f : value % 32 == 0 ? 0.075f : 0.045f;
        graphics.setColour(palette.grid.withAlpha(fine ? alpha : 0.13f));
        graphics.drawHorizontalLine(roundToInt(y), grid.getX(), grid.getRight());
    }

    const int stride = subdivide(4, 1, grid.getWidth() * gridStep() / visibleDuration());
    for (int step = firstGridStep(); step <= lastGridStep(); ++step) {
        if (step % stride == 0) {
            const float alpha = step % 16 == 0 ? 0.15f : step % 4 == 0 ? 0.09f : 0.04f;
            graphics.setColour(palette.grid.withAlpha(fine ? alpha : 0.15f));
            graphics.drawVerticalLine(roundToInt(xForTime(step * gridStep())),
                    grid.getY(), grid.getBottom());
        }
    }
}

void PresetMidiEditor::paintLaneLabel(Graphics& graphics, Rectangle<float> grid,
        const String& label) const {
    graphics.setColour(palette.text.withAlpha(0.85f));
    graphics.setFont(FontOptions(10.f));
    graphics.drawText(label, grid.reduced(8.f, 4.f).removeFromTop(16.f),
            Justification::topRight);
}

namespace {

void paintPoint(Graphics& g, const MidiEditorPalette& palette, bool selected) {
    if (selected) {
        g.setColour(palette.focus);
        g.fillEllipse(0.5f, 0.5f, 9.f, 9.f);
    }
    g.setColour(selected ? palette.grid : palette.patternAutomation);
    g.fillEllipse(2.5f, 2.5f, 5.f, 5.f);
    g.setColour(palette.dockSurface);
    g.drawEllipse(2.5f, 2.5f, 5.f, 5.f, 0.75f);
}

Image controlMarker(float scale, bool selected, const MidiEditorPalette& palette) {
    const int size = roundToInt(10.f * scale);
    Image image(Image::ARGB, size, size, true);
    Graphics g(image);
    g.addTransform(AffineTransform::scale(scale));
    paintPoint(g, palette, selected);
    return image;
}

void drawMarker(Graphics& g, const Image& image, Point<float> point, float scale) {
    const auto pixel = (point * scale).roundToInt();
    g.setOpacity(1.f);
    g.drawImageTransformed(image, AffineTransform::translation((float) (pixel.x - image.getWidth() / 2),
            (float) (pixel.y - image.getHeight() / 2)).scaled(1.f / scale));
}

}

void PresetMidiEditor::paintModulation(Graphics& graphics) {
    Graphics::ScopedSaveState saveState(graphics);
    const auto area = automationBounds();
    if (!graphics.reduceClipRegion(area.withX(0.f).withRight((float) getWidth()).getSmallestIntegerContainer())) {
        return;
    }
    const float scale = graphics.getInternalContext().getPhysicalPixelScaleFactor();
    if (scale != controlScale) {
        controlScale = scale;
        controlLayer = {};
        controlDot = controlMarker(scale, false, palette);
        selectedDot = controlMarker(scale, true, palette);
    }
    const auto drawLanes = [&](Graphics& target) {
        for (const int controller : controllers) {
            paintModulationLane(target, controller);
        }
    };
    // Cursor and selection overlays leave the lane intact. A point edit
    // rerasterises just the strips touching its old and new segments.
    if (onControlEdit && !area.isEmpty()) {
        if (controlLayer.isNull()) {
            controlLayer = Image(Image::RGB, roundToInt(getWidth() * scale),
                    jmax(1, roundToInt(area.getHeight() * scale)), true);
            dirtyColumns = { 0, getWidth() };
        }
        if (!dirtyColumns.isEmpty()) {
            Graphics layer(controlLayer);
            const auto columns = ControlCurve::paintColumns(dirtyColumns, getWidth());
            dirtyColumns = {};
            const int left = roundToInt(columns.getStart() * scale);
            layer.reduceClipRegion(left, 0, roundToInt(columns.getEnd() * scale) - left, controlLayer.getHeight());
            layer.fillAll(palette.dockSurface);
            layer.addTransform(AffineTransform::translation(0.f, -area.getY()).scaled(scale));
            drawLanes(layer);
        }
        graphics.setOpacity(1.f);
        graphics.drawImageTransformed(controlLayer, AffineTransform::scale(1.f / scale).translated(0.f, area.getY()));
    } else {
        drawLanes(graphics);
    }
    const auto& hot = activeSegment ? activeSegment : hoveredSegment;
    if (hot && (activeSegment || hot->onGrip)) {
        const auto& region = controlRegions[hot->region];
        const auto& point = hot->index < 0 ? *region.before : sequence.controls[(size_t) hot->index];
        const auto grid = controlGrid(region.controller).reduced(4.f);
        const auto tag = grid.withWidth(102.f).withHeight(19.f);
        graphics.setColour(palette.dockSurface.withAlpha(0.95f));
        graphics.fillRoundedRectangle(tag, 4.f);
        graphics.setColour(palette.bendGrip);
        graphics.setFont(FontOptions(12.f));
        graphics.drawText("Sharpness " + String(roundToInt(point.bend.sharpness * 100.)) + "%",
                tag, Justification::centred);
    }
    // The box changes the selection only. Keep the grid, curve and unselected
    // handles cached and draw one highlight per occupied display pixel.
    if (!boxedControls.empty()) {
        Graphics::ScopedSaveState clip(graphics);
        graphics.reduceClipRegion(area.getSmallestIntegerContainer());
        Point<int> previous(-1, -1);
        for (const int index : boxedControls) {
            const auto point = controlPosition(sequence.controls[(size_t) index]);
            const auto pixel = (point * scale).roundToInt();
            if (pixel != previous && graphics.clipRegionIntersects({ roundToInt(point.x) - 5,
                    roundToInt(point.y) - 5, 11, 11 })) {
                drawMarker(graphics, selectedDot, point, scale);
                previous = pixel;
            }
        }
    }
    if (recordingPreview) {
        paintRecording(graphics, recordingPreview());
    }
    if (controlBox) {
        graphics.setColour(palette.focus.withAlpha(0.14f));
        graphics.fillRoundedRectangle(*controlBox, 3.f);
        graphics.setColour(palette.focus);
        graphics.drawRoundedRectangle(*controlBox, 3.f, 1.5f);
    }
}

void PresetMidiEditor::paintCurvePoint(Graphics& g, Point<float> p, bool selected) const {
    Graphics::ScopedSaveState save(g);
    g.addTransform(AffineTransform::translation(p.x - 5.f, p.y - 5.f));
    paintPoint(g, palette, selected);
}

void PresetMidiEditor::paintCurveGrip(Graphics& graphics, Point<float> p, bool active) const {
    const float radius = active ? 5.f : 3.5f;
    const auto dot = Rectangle<float>(radius * 2.f, radius * 2.f).withCentre(p);
    graphics.setColour(palette.dockSurface);
    graphics.fillEllipse(dot.expanded(1.25f));
    graphics.setColour(palette.bendGrip);
    graphics.fillEllipse(dot);
}

void PresetMidiEditor::paintBendGrips(Graphics& graphics, const std::vector<Vertex>& vertices,
        size_t regionIndex) const {
    const auto clip = graphics.getClipBounds().expanded(10).toFloat();
    const auto range = ControlCurve::visibleVertices(vertices, rawTimeAt(clip.getX()), rawTimeAt(clip.getRight()),
            [](const Vertex& v) { return v.point->timeSeconds; });
    const auto& hot = activeSegment ? activeSegment : hoveredSegment;
    for (size_t i = range.getStart() + 1; i < range.getEnd(); ++i) {
        const auto& start = vertices[i - 1];
        const auto a = controlPosition(*start.point);
        const auto b = controlPosition(*vertices[i].point);
        if (b.x - a.x < ControlCurve::gripWidth || a.y == b.y) {
            continue;
        }
        const auto p = ControlCurve::grip(a, b, *start.point);
        const bool active = hot && hot->region == regionIndex && hot->index == start.index;
        if (!clip.contains(p)) {
            continue;
        }
        paintCurveGrip(graphics, p, active);
    }
}

void PresetMidiEditor::paintModulationLane(Graphics& graphics, int controller) const {
    const auto grid = controlGrid(controller);
    if (!grid.intersects(automationBounds())) {
        return;
    }
    paintLaneGrid(graphics, grid, Lane::Automation);
    Graphics::ScopedSaveState saveState(graphics);
    if (!graphics.reduceClipRegion(grid.getSmallestIntegerContainer())) {
        return;
    }
    const auto visible = graphics.getClipBounds().expanded(9).toFloat();
    auto curve = [&](const ControlRegion& region, size_t regionIndex) {
        Graphics::ScopedSaveState clip(graphics);
        const float left = xForTime(region.seconds.getStart());
        double endTime = region.seconds.getEnd();
        if (automationOnly && activeControl >= 0) {
            endTime = jmax(endTime, sequence.controls[(size_t) activeControl].timeSeconds);
        }
        const float right = xForTime(endTime);
        Rectangle<float> bounds(left, grid.getY(), right - left, grid.getHeight());
        if (!graphics.reduceClipRegion(bounds.getSmallestIntegerContainer())) {
            return;
        }
        if (onControlEdit) {
            graphics.setColour(palette.patternAutomation.withAlpha(0.06f));
            graphics.fillRect(bounds);
            graphics.setColour(palette.patternAutomation.withAlpha(0.4f));
            graphics.drawVerticalLine(roundToInt(left), grid.getY(), grid.getBottom());
            if (automationOnly && right < grid.getRight()) {
                graphics.drawVerticalLine(roundToInt(right) - 1, grid.getY(), grid.getBottom());
            }
        }
        const auto vertices = controlVertices(region);
        ControlCurve::paintStrips(graphics, [&](int from, int to) {
            Path line, highlight;
            const auto& hot = activeSegment ? activeSegment : hoveredSegment;
            const auto range = ControlCurve::visibleVertices(vertices, rawTimeAt(from - 5.f),
                    rawTimeAt(to + 5.f), [](const Vertex& v) { return v.point->timeSeconds; });
            for (size_t i = range.getStart(); i < range.getEnd(); ++i) {
                const auto end = controlPosition(*vertices[i].point);
                if (i == range.getStart()) {
                    line.startNewSubPath(onControlEdit && i == 0 ? jmin(left, end.x) : end.x, end.y);
                    line.lineTo(end);
                    continue;
                }
                const auto& start = vertices[i - 1];
                if (hot && hot->region == regionIndex && hot->index == start.index) {
                    highlight.startNewSubPath(line.getCurrentPosition());
                    ControlCurve::append(highlight, end, *start.point);
                }
                ControlCurve::append(line, end, *start.point);
            }
            if (!line.isEmpty()) {
                if (onControlEdit && !region.after && range.getEnd() == vertices.size()) {
                    line.lineTo(right, line.getCurrentPosition().y);
                }
                Path fill(line);
                fill.lineTo(line.getBounds().getRight(), grid.getBottom());
                fill.lineTo(line.getBounds().getX(), grid.getBottom());
                fill.closeSubPath();
                graphics.setColour(palette.patternAutomation.withAlpha(0.045f));
                graphics.fillPath(fill);
                graphics.setColour(palette.patternAutomation.withAlpha(0.9f));
                graphics.strokePath(line, PathStrokeType(1.3f));
                if (!highlight.isEmpty()) {
                    graphics.strokePath(highlight,
                            PathStrokeType(3.5f, PathStrokeType::curved, PathStrokeType::rounded));
                }
            }
        });
        if (onCurveEdit) {
            paintBendGrips(graphics, vertices, regionIndex);
        }
    };
    if (!onControlEdit) {
        curve({ controller, { 0., sequence.durationSeconds }, 0, sequence.controls.size(), {}, {} }, 0);
    } else {
        for (size_t i = 0; i < controlRegions.size(); ++i) {
            const auto& region = controlRegions[i];
            if (region.controller == controller) {
                curve(region, i);
            }
        }
    }
    for (size_t index = 0; index < sequence.controls.size(); ++index) {
        const auto& control = sequence.controls[index];
        if (control.controller != controller) {
            continue;
        }
        const auto [x, y] = controlPosition(control);
        if (!visible.contains(x, y)) {
            continue;
        }
        if ((int) index == hoveredControl || (int) index == activeControl) {
            graphics.setColour(palette.patternAutomation.withAlpha(0.28f));
            graphics.fillEllipse(x - 7.f, y - 7.f, 14.f, 14.f);
            graphics.setColour(palette.text);
            graphics.drawEllipse(x - 5.f, y - 5.f, 10.f, 10.f, 1.f);
        }
        if ((int) index != selectedControl && (int) index != hoveredControl) {
            drawMarker(graphics, controlDot, { x, y }, controlScale);
            continue;
        }
        graphics.setColour(palette.grid);
        graphics.fillEllipse(x - 2.5f, y - 2.5f, 5.f, 5.f);
        graphics.setColour(palette.dockSurface);
        graphics.drawEllipse(x - 2.5f, y - 2.5f, 5.f, 5.f, 0.75f);
    }
    paintLaneLabel(graphics, grid, controlLabel ? controlLabel(controller) : controller == 1 ? "MOD" : "CC " + String(controller));
}

void PresetMidiEditor::paintPlaybackCursor(Graphics& graphics) const {
    const double position = fixedClip ? cursorSeconds : cursorPosition();
    const float x = xForTime(position);
    if (x >= noteGrid().getX() && x <= noteGrid().getRight()) {
        graphics.setColour(palette.navigationAccent.withAlpha(0.92f));
        const float height = fixedClip ? 10.f : 5.f;
        Graphics::ScopedSaveState save(graphics);
        const bool expression = tools && tools->expressionMode();
        if (expression) {
            graphics.excludeClipRegion(tools->lane.bar().toNearestInt());
        }
        PlaybackCursor::paint(graphics, x + 0.5f, noteGrid().getY() - height,
                expression ? getHeight() : automationBounds().getBottom(), height);
    }
    if (fixedClip) {
        return;
    }
    const float mapX = miniMap().getX() + miniMap().getWidth()
            * (float) (position / sequence.durationSeconds);
    graphics.setColour(palette.navigationAccent);
    graphics.drawVerticalLine(roundToInt(mapX),
            miniMap().getY(), miniMap().getBottom());
}

}
