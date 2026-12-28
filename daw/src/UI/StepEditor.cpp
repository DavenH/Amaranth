#include "UI/StepEditor.h"

namespace Daw {
using namespace juce;

StepEditor::StepEditor(const Theme& theme, const Image& grain, AudioPreview& preview) :
        palette(theme)
    ,   texture(grain)
    ,   waveforms(preview) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setName("Steps");
}

void StepEditor::bind(Tree selectedClip) {
    const auto track = selectedClip.getParent();
    const bool builtin = (bool) track["studioKit"] && !track.getChildWithName("instrument").isValid();
    if (studio != builtin) {
        studio = builtin;
        resized();
    }
    const bool changed = clip != selectedClip;
    if (changed) {
        cursor = -1;
    }
    if (changed || source.getArray() != selectedClip["notes"].getArray()
            || length != (double) selectedClip["lengthBeats"] || offset != (double) selectedClip["offset"]
            || humanize != (int) selectedClip["humanize"]
            || swing != (int) selectedClip.getProperty("swing", 50)) {
        clip = selectedClip;
        source = clip["notes"];
        length = clip["lengthBeats"];
        offset = clip["offset"];
        pages = jmax(1, (int) std::ceil(length / 4));
        loadPage(changed ? 0 : page);
    }
    repaint();
}

void StepEditor::loadPage(int index) {
    page = jlimit(0, pages - 1, index);
    drag = Drag::None;
    swing = clip.getProperty("swing", 50);
    humanize = clip["humanize"];
    cells = {};
    for (int i = 0; i < source.size(); ++i) {
        const auto& note = source[i];
        const int row = Kit::lane(note["pitch"]);
        const double position = ((double) note["beat"] - offset - page * 4) * 4;
        const int col = roundToInt(position);
        if (row >= 0 && available(col) && std::abs(position - col) < 1.e-6) {
            cells[row][col] = { i, note.getProperty("velocity", 100) };
        }
    }
    repaint();
}

bool StepEditor::available(int col) const {
    return isPositiveAndBelow(col, Kit::columns) && page * 4 + col * .25 < length;
}

void StepEditor::setPosition(double beat, bool playing) {
    const double local = beat - (double) clip["startBeat"];
    int position = local >= 0 && local < length ? (int) (local * 4) : -1;
    if (position >= 0 && Kit::swingBeat(offset + position * .25, swing) > offset + local) {
        --position;
    }
    if (cursor == position) {
        return;
    }
    const int old = cursor;
    cursor = position;
    if (playing && cursor >= 0 && cursor / 16 != page && drag == Drag::None
            && (old < 0 || cursor / 16 != old / 16)) {
        loadPage(cursor / 16);
    }
    for (int value : { old, cursor }) {
        if (value >= 0 && value / 16 == page) {
            repaint(strip(value % 16).expanded(2, 0));
        }
    }
}

void StepEditor::resized() {
    auto area = getLocalBounds();
    header = area.removeFromTop(getHeight() < 340 ? 30 : 36);
    auto tools = header.reduced(8, 3);
    roll = tools.removeFromLeft(80);
    tools.removeFromLeft(getWidth() < 1040 ? 108 : 174);
    copy = tools.removeFromLeft(80);
    unique = tools.removeFromLeft(100);
    const int width = jlimit(56, 110, (tools.getWidth() - 449) / 2);
    reroll = tools.removeFromRight(46);
    tools.removeFromRight(55);
    variation = tools.removeFromRight(width);
    tools.removeFromRight(130);
    slider = tools.removeFromRight(width);
    tools.removeFromRight(62);
    next = tools.removeFromRight(28);
    tools.removeFromRight(94);
    previous = tools.removeFromRight(28);
    area.removeFromLeft(studio ? 274 : 198);
    ruler = area.removeFromTop(getHeight() < 340 ? 18 : 22);
    velocity = area.removeFromBottom(jlimit(46, 125, getHeight() / 5));
    grid = area;
}

StepEditor::Area StepEditor::strip(int col) const {
    const auto x = [&](int i) { return grid.getX() + grid.getWidth() * i / Kit::columns; };
    return Area::leftTopRightBottom(x(col), ruler.getY(), x(col + 1), velocity.getBottom());
}

int StepEditor::column(int x) const {
    for (int col = 0; col < Kit::columns; ++col) {
        if (strip(col).contains(x, grid.getY())) {
            return col;
        }
    }
    return -1;
}

StepEditor::Area StepEditor::lane(int row) const {
    const auto y = [&](int i) { return grid.getY() + grid.getHeight() * i / Kit::size; };
    return Area::leftTopRightBottom(0, y(row), getWidth(), y(row + 1));
}

StepEditor::Area StepEditor::pad(int row, int col) const {
    return strip(col).getIntersection(lane(row));
}

StepEditor::Area StepEditor::waveform(int row) const {
    return lane(row).withX(142).withWidth(72);
}

StepEditor::Area StepEditor::mix(int row, bool solo) const {
    return lane(row).withWidth(24).withX(grid.getX() - (solo ? 30 : 55)).reduced(1, 0);
}

void StepEditor::timerCallback() {
    stopTimer();
    send(object({ { "type", "audition" }, { "trackId", previewTrack }, { "pitch", -1 } }));
}

void StepEditor::audition() {
    if (isTimerRunning()) {
        timerCallback();
    }
    previewTrack = clip.getParent()["id"].toString();
    send(object({ { "type", "audition" }, { "trackId", previewTrack }, { "pitch", Kit::pitches[selected] } }));
    startTimer(140);
}

void StepEditor::setVelocity(int x, int y) {
    const int col = column(x);
    if (available(col) && cells[selected][col].velocity) {
        step = col;
    }
    cells[selected][step].velocity = jlimit(1, 127, roundToInt(
            127. * (velocity.getBottom() - 7 - y) / (velocity.getHeight() - 14)));
    repaint();
}

void StepEditor::adjustTiming(const MouseEvent& e) {
    const bool groove = drag == Drag::Swing;
    const auto rail = groove ? slider : variation;
    const int low = groove ? 50 : 0;
    const int range = groove ? 25 : 30;
    int value = low + roundToInt(range * (e.x - rail.getX()) / (double) rail.getWidth());
    if (e.getNumberOfClicks() > 1) {
        value = low;
    } else if (e.mods.isShiftDown()) {
        value = initial + e.getDistanceFromDragStartX() / 8;
    }
    (groove ? swing : humanize) = jlimit(low, low + range, value);
    repaint(header);
}

void StepEditor::mouseDown(const MouseEvent& e) {
    if (!clip.isValid() || e.mods.isPopupMenu()) {
        return;
    }
    const auto p = e.getPosition();
    const auto track = clip.getParent();
    const int col = column(e.x);
    if (roll.contains(p)) {
        send(object({ { "type", "setSteps" }, { "trackId", track["id"] }, { "steps", false } }));
    } else if (copy.contains(p)) {
        duplicate();
    } else if (unique.contains(p) && clip.hasProperty("patternId")) {
        send(object({ { "type", "makeClipUnique" }, { "clipId", clip["id"] } }));
    } else if (reroll.contains(p) && humanize > 0) {
        send(object({ { "type", "setHumanize" }, { "clipId", clip["id"] },
                { "timingSeed", Random::getSystemRandom().nextInt(2147483647) } }));
    } else if (slider.expanded(4, 0).contains(p) || variation.expanded(4, 0).contains(p)) {
        drag = slider.expanded(4, 0).contains(p) ? Drag::Swing : Drag::Humanize;
        initial = drag == Drag::Swing ? swing : humanize;
        adjustTiming(e);
    } else if (previous.contains(p) || next.contains(p)) {
        loadPage(page + (previous.contains(p) ? -1 : 1));
    } else if (ruler.contains(p) && available(col)) {
        send(object({ { "type", "seek" }, { "beat", (double) clip["startBeat"] + page * 4 + col * .25 } }));
    } else if (velocity.contains(p) && available(col)) {
        step = col;
        drag = Drag::Velocity;
        setVelocity(e.x, e.y);
    } else {
        for (int row = 0; row < Kit::size; ++row) {
            if (!lane(row).contains(p)) {
                continue;
            }
            if (studio && waveform(row).contains(p)) {
                selected = row;
                chooseSample(row);
            } else if (mix(row, false).contains(p) || mix(row, true).contains(p)) {
                const char* key = mix(row, true).contains(p) ? "kitSolo" : "kitMute";
                send(object({ { "type", "setKitMix" }, { "trackId", track["id"] },
                        { key, (int) track[key] ^ (1 << row) } }));
            } else if (e.x < grid.getX()) {
                selected = row;
                audition();
            } else if (available(col)) {
                selected = row;
                step = col;
                drag = Drag::Tap;
                initial = cells[row][col].velocity;
                if (!initial) {
                    cells[row][col].velocity = 103;
                    if (!Kit(track).silent(row)) {
                        audition();
                    }
                }
            }
            repaint();
            return;
        }
    }
}

void StepEditor::mouseDrag(const MouseEvent& e) {
    const int dx = e.getDistanceFromDragStartX();
    const int dy = e.getDistanceFromDragStartY();
    if (drag == Drag::Tap && jmax(std::abs(dx), std::abs(dy)) >= 4) {
        drag = std::abs(dx) > std::abs(dy) ? Drag::Paint : Drag::Adjust;
    }
    if (drag == Drag::Swing || drag == Drag::Humanize) {
        adjustTiming(e);
    } else if (drag == Drag::Velocity) {
        setVelocity(e.x, e.y);
    } else if (drag == Drag::Adjust) {
        cells[selected][step].velocity = jlimit(1, 127, (initial ? initial : 103) - dy / (e.mods.isShiftDown() ? 5 : 1));
        repaint();
    } else if (drag == Drag::Paint) {
        const int col = column(e.x);
        if (available(col)) {
            for (int j = jmin(step, col); j <= jmax(step, col); ++j) {
                auto& value = cells[selected][j].velocity;
                if (initial || !value) {
                    value = initial ? 0 : 103;
                }
            }
            step = col;
            repaint();
        }
    }
}

void StepEditor::commit() {
    if (clip["notes"].getArray() != source.getArray() || offset != (double) clip["offset"]
            || length != (double) clip["lengthBeats"]) {
        bind(clip);
        return;
    }
    Array<var> notes;
    if (source.isArray()) {
        notes = *source.getArray();
    }
    Array<int> removed;
    bool changed = false;
    for (int col = 0; col < Kit::columns; ++col) {
        const auto& hit = cells[selected][col];
        if (hit.index < 0 && hit.velocity) {
            notes.add(object({ { "beat", offset + page * 4 + col * .25 }, { "duration", .125 },
                    { "pitch", Kit::pitches[selected] }, { "velocity", hit.velocity } }));
            changed = true;
        } else if (hit.index >= 0 && hit.velocity == 0) {
            removed.add(hit.index);
        } else if (hit.index >= 0 && hit.velocity != (int) source[hit.index].getProperty("velocity", 100)) {
            auto note = source[hit.index].clone();
            note.getDynamicObject()->setProperty("velocity", hit.velocity);
            notes.set(hit.index, note);
            changed = true;
        }
    }
    removed.sort();
    for (int i = removed.size(); --i >= 0;) {
        notes.remove(removed[i]);
    }
    if (changed || !removed.isEmpty()) {
        send(object({ { "type", "setNotes" }, { "clipId", clip["id"] }, { "notes", notes } }));
        source = clip["notes"];
        loadPage(page);
    }
}

void StepEditor::mouseUp(const MouseEvent&) {
    const auto gesture = std::exchange(drag, Drag::None);
    if (gesture == Drag::Humanize) {
        if (humanize != (int) clip["humanize"]) {
            send(object({ { "type", "setHumanize" }, { "clipId", clip["id"] }, { "humanize", humanize } }));
            humanize = clip["humanize"];
        }
    } else if (gesture == Drag::Swing) {
        if (swing != (int) clip.getProperty("swing", 50)) {
            send(object({ { "type", "setSwing" }, { "clipId", clip["id"] }, { "swing", swing } }));
            swing = clip.getProperty("swing", 50);
        }
    } else if (gesture != Drag::None) {
        if (gesture == Drag::Tap && initial) {
            cells[selected][step].velocity = 0;
        }
        commit();
    }
    repaint();
}

String StepEditor::getTooltip() {
    if (slider.contains(hover)) {
        return "50% is straight. Shift-drag for fine control, double-click to reset.";
    }
    if (variation.contains(hover)) {
        return "Timing spread per hit. Shift-drag for fine control, double-click to reset.";
    }
    if (reroll.contains(hover)) {
        return "New timing offsets for this pattern and its linked copies";
    }
    if (studio) {
        for (int row = 0; row < Kit::size; ++row) {
            if (waveform(row).contains(hover)) {
                const auto slot = clip.getParent().getChildWithProperty("kitLane", row);
                const auto name = slot.getProperty("name", Kit::names[row]).toString();
                return name + "  •  Choose a sample for this track";
            }
        }
    }
    return {};
}

void StepEditor::mouseMove(const MouseEvent& e) {
    const auto previousHover = hover;
    hover = e.getPosition();
    for (const auto point : { previousHover, hover }) {
        const auto col = column(point.x);
        repaint(header.contains(point) ? header : col < 0 ? getLocalBounds().withWidth(grid.getX()) : strip(col));
    }
}

void StepEditor::mouseExit(const MouseEvent&) {
    hover = { -1, -1 };
    repaint();
}

bool StepEditor::keyPressed(const KeyPress& key) {
    if (key == KeyPress::escapeKey && drag != Drag::None) {
        loadPage(page);
        return true;
    }
    if (drag != Drag::None || key.getModifiers().isAnyModifierKeyDown()) {
        return false;
    }
    if (key == KeyPress::leftKey || key == KeyPress::rightKey) {
        loadPage(page + (key == KeyPress::leftKey ? -1 : 1));
        return true;
    }
    if (key == KeyPress::upKey || key == KeyPress::downKey) {
        auto& value = cells[selected][step].velocity;
        if (value > 0) {
            value = jlimit(1, 127, value + (key == KeyPress::upKey ? 1 : -1));
            commit();
        }
        return true;
    }
    return false;
}

}
