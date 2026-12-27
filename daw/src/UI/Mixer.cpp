#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

namespace {

constexpr double floorDb = -60.;
constexpr double ceilingDb = 6.;
constexpr int railWidth = 100;
constexpr int volumeWidth = 116;

struct Strip {
    using Box = Rectangle<int>;

    explicit Strip(Box area) {
        fader = area.removeFromRight(volumeWidth);
        rail = fader.withSizeKeepingCentre(railWidth, 3);
        value = fader.withY(jmax(fader.getY() + 1, rail.getY() - 19)).withHeight(13);
        const int height = jmin(36, area.getHeight() - 4);
        add = area.removeFromRight(21).withSizeKeepingCentre(18, height);
        inserts = area.withTrimmedLeft(4).withSizeKeepingCentre(area.getWidth() - 4, height);
    }

    Box cell(int index) const {
        const int x = inserts.getX() + inserts.getWidth() * index / effectSlotCount;
        const int end = inserts.getX() + inserts.getWidth() * (index + 1) / effectSlotCount;
        return inserts.withLeft(x).withRight(end);
    }

    int indexAt(Point<int> point) const {
        for (int i = 0; i < effectSlotCount; ++i) {
            if (cell(i).contains(point)) {
                return i;
            }
        }
        return -1;
    }

    int levelX(double db) const {
        return rail.getX() + roundToInt(jmap(jlimit(floorDb, ceilingDb, db), floorDb, ceilingDb, 0., (double) railWidth));
    }

    Box inserts, add, fader, rail, value;
};

void paintFader(Graphics& g, const Strip& strip, const Theme& palette, Colour tint,
                double gain, const std::array<float, 2>& peaks, bool active) {
    const auto rail = strip.rail;
    const int x = strip.levelX(gain);
    const int unity = strip.levelX(0.);
    g.setColour(palette.border);
    g.fillRect(rail);
    g.fillRect(unity, rail.getY() - 7, 1, 5);
    g.setColour(tint);
    g.fillRect(rail.withRight(x));
    for (int ch = 0; ch < 2; ++ch) {
        const int peak = strip.levelX(Decibels::gainToDecibels(peaks[ch]));
        for (int pixel = rail.getX(); pixel < rail.getRight(); pixel += 4) {
            g.setColour(pixel >= peak ? palette.border.withAlpha(0.42f)
                    : pixel >= unity ? palette.destructive : tint);
            g.fillRect(pixel, rail.getY() + 10 + 4 * ch, 3, 3);
        }
    }
    const Rectangle<float> thumb((float) x - 5.f, rail.getY() - 5.f, 10.f, 13.f);
    g.setColour(active ? palette.copper : palette.text);
    g.fillRoundedRectangle(thumb, 2.f);
    g.setColour(palette.surface);
    const auto dot = thumb.withSizeKeepingCentre(2.f, 2.f);
    for (float offset : { -3.5f, 0.f, 3.5f }) {
        g.fillEllipse(dot.translated(0.f, offset));
    }
    g.setFont(FontOptions(12.f, Font::bold));
    g.setColour(palette.text);
    const bool right = strip.fader.getHeight() < 44 && x < rail.getCentreX();
    g.drawText(String(gain, 1), strip.value.reduced(8, 0), right ? Justification::centredRight : Justification::centredLeft);
}

void paintEmptySlot(Graphics& g, Rectangle<float> face, const Theme& palette, bool hover, bool add) {
    const auto fill = palette.mesa ? palette.border.withAlpha(add ? 0.32f : 0.27f)
                                   : palette.insetBackground.withAlpha(0.68f);
    g.setColour(hover ? palette.areaSelection : fill);
    g.fillRoundedRectangle(face, 2.f);
    if (!palette.mesa || !add) {
        g.setColour(palette.mesa ? palette.border : palette.strongBorder.withAlpha(hover ? 1.f : 0.75f));
        g.drawRoundedRectangle(face.reduced(0.5f), 2.f, palette.mesa ? 0.8f : 1.f);
    }
}

void paintCell(Graphics& g, Rectangle<int> bounds, Tree slot, const Theme& palette, Colour tint,
               bool expanded, bool hover, bool missing) {
    const auto face = bounds.reduced(expanded ? 2 : 1, 1).toFloat();
    if (!slot.isValid()) {
        paintEmptySlot(g, face, palette, hover, false);
        return;
    }
    const bool bypassed = slot["bypass"];
    const auto ink = missing ? palette.destructive : bypassed ? palette.mutedText : tint;
    g.setColour(hover ? palette.areaSelection : ink.withAlpha(0.22f));
    g.fillRoundedRectangle(face, 2.f);
    g.setColour(ink);
    auto stripe = face.withSizeKeepingCentre(3.f, 20.f);
    if (expanded) {
        stripe.setX(face.getX() + 3.f);
    }
    g.fillRoundedRectangle(stripe, 1.f);
    if (bypassed) {
        g.setColour(palette.surface);
        g.fillRect(stripe.withSizeKeepingCentre(3.f, 5.f));
    }
    if (expanded) {
        auto label = bounds.withTrimmedLeft(12).withTrimmedRight(13);
        g.setColour(missing || bypassed ? ink : palette.text);
        g.drawText(slot["name"].toString(), label, Justification::centredLeft);
        if (bypassed) {
            g.fillRect(label.withSizeKeepingCentre(label.getWidth(), 1));
        }
        g.setColour(palette.mutedText);
        for (int j = 0; j < 6; ++j) {
            g.fillRect(bounds.getRight() - 11 + j % 2 * 4, bounds.getCentreY() - 5 + j / 2 * 4, 2, 2);
        }
    }
}

}

void Workspace::layoutMixer() {
    strips.clear();
    maxOffset = 0;
    if (mixer.isEmpty()) {
        return;
    }
    auto append = [&](Tree track, Area row) {
        auto area = row.withX(mixer.getX()).withWidth(mixer.getWidth());
        strips.push_back({ track, area, effectSlots(track) });
        maxOffset = jmax(maxOffset, (int) strips.back().slots.size() - effectSlotCount);
        strips.back().slots.resize(jmax((size_t) effectSlotCount, strips.back().slots.size()));
    };
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        if (rows[i].controller < 0) {
            append(rows[i].track, clipRow(i));
        } else if (!rows[i].values) {
            rows[i].values.emplace().bind(rows[i].track, rows[i].controller);
        }
    }
    append(find(session.project(), "master"), masterLane);
    insertOffset = jmin(insertOffset, maxOffset);
    updateMixer();
}

void Workspace::updateMixer() {
    if (mixer.isEmpty()) {
        return;
    }
    for (auto& strip : strips) {
        const String id = strip.track["id"];
        const std::array<float, 2> peaks { session.audio().peak(id, 0), session.audio().peak(id, 1) };
        if (strip.peaks != peaks) {
            strip.peaks = peaks;
            repaint(strip.bounds.withTrimmedLeft(mixer.getWidth() - volumeWidth));
        }
    }
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        auto& lane = rows[i];
        if (lane.values) {
            const int value = lane.values->valueAt(displayBeat * 60. / lane.tempo);
            if (value != lane.value) {
                lane.value = value;
                repaint(mixer.withY(trackBounds(i).getY()).withHeight(lane.height));
            }
        }
    }
}

void Workspace::paintController(Graphics& g, int i) {
    const auto& lane = rows[i];
    auto area = trackBounds(i).withWidth(laneStart());
    const auto tint = colour(lane.track);
    auto barArea = area.removeFromRight(volumeWidth).withSizeKeepingCentre(railWidth, 3);
    g.setFont(FontOptions(12.f, Font::bold));
    g.setColour(palette.text);
    g.drawText(String(lane.value), area.removeFromRight(26), Justification::centredRight);
    g.setColour(tint);
    g.drawText(controllerLabel(lane.controller), area.withTrimmedLeft(39).withTrimmedRight(8), Justification::centredLeft);
    g.setColour(palette.border);
    g.fillRect(barArea);
    g.setColour(tint);
    g.fillRect(barArea.withWidth(roundToInt(railWidth * lane.value / 127.f)));
}

void Workspace::paintStrip(Graphics& g, const MixRow& row) {
    auto track = row.track;
    const Strip strip(row.bounds);
    const auto tint = colour(track);
    g.setFont(FontOptions(12.f));
    const int offset = row.offset(insertOffset);
    std::array<Tree, effectSlotCount> cells;
    std::copy_n(row.slots.begin() + offset, effectSlotCount, cells.begin());
    const int source = (int) original - offset;
    const int target = effectTarget - offset;
    const bool lifting = gesture == Gesture::Effect && effectDelta.has_value()
            && isPositiveAndBelow(source, effectSlotCount) && cells[source] == dragging;
    if (lifting && isPositiveAndBelow(target, effectSlotCount)) {
        reorderEffects(cells, source, target);
    }
    auto draw = [&](Area cell, Tree slot, bool hover) {
        paintCell(g, cell, slot, palette, tint, mode == Mode::Mixer, hover,
                slot.isValid() && !session.busy() && !session.audio().plugin(slot["id"]));
    };
    for (int k = 0; k < effectSlotCount; ++k) {
        const auto cell = strip.cell(k);
        if (lifting && cells[k] == dragging) {
            draw(cell, {}, k == target);
        } else {
            draw(cell, cells[k], !lifting && controlHover == cell);
        }
    }
    if (lifting) {
        auto cell = strip.cell(source);
        cell.setX(jlimit(strip.inserts.getX(), strip.inserts.getRight() - cell.getWidth(), cell.getX() + *effectDelta));
        cell.translate(0, -3);
        g.setColour(palette.surface);
        g.fillRoundedRectangle(cell.toFloat(), 3.f);
        draw(cell, dragging, target >= 0);
    }
    paintEmptySlot(g, strip.add.reduced(0, 1).toFloat(), palette, controlHover == strip.add, true);
    g.setColour(palette.text);
    g.drawText(row.firstEmpty(insertOffset) < 0 ? "..." : "+", strip.add, Justification::centred);
    const bool moving = gesture == Gesture::Gain && dragging == track;
    paintFader(g, strip, palette, tint, moving ? dragValue : (double) track["gain"], row.peaks,
            moving || controlHover == strip.fader);
}

void Workspace::dragGain(const MouseEvent& e) {
    const double delta = e.getDistanceFromDragStartX() * (ceilingDb - floorDb) / railWidth;
    dragValue = jlimit(floorDb, ceilingDb, original + delta * (e.mods.isShiftDown() ? 0.1 : 1.));
    if (dragging.getParent() == session.project()) {
        session.audio().previewMix(dragging["id"], (float) dragValue, (float) dragging["pan"]);
    }
}

void Workspace::setMix(Tree track, const String& key, var value) {
    String name = "set" + key.substring(0, 1).toUpperCase() + key.substring(1);
    send(object({ { "type", key == "gain" ? String("setTrackGain") : name },
            { "trackId", track["id"] }, { Identifier(key), value } }));
}

const Workspace::MixRow* Workspace::mixRowAt(Point<int> point) const {
    for (auto it = strips.rbegin(); it != strips.rend(); ++it) {
        if (it->bounds.contains(point)) {
            return &*it;
        }
    }
    return nullptr;
}

Workspace::Area Workspace::mixerControlAt(Point<int> point, String& hint, MouseCursor& cursor) const {
    const auto* row = mixRowAt(point);
    if (!row) {
        return {};
    }
    const Strip strip(row->bounds);
    if (strip.fader.contains(point)) {
        cursor = MouseCursor::LeftRightResizeCursor;
        hint = "Gain: drag horizontally, Shift for fine adjustment";
        return strip.fader;
    }
    cursor = MouseCursor::PointingHandCursor;
    const int k = strip.indexAt(point);
    if (k >= 0) {
        const int offset = row->offset(insertOffset);
        auto slot = row->slots[offset + k];
        hint = slot.isValid() ? ((bool) slot["bypass"] ? "Enable " : "Bypass ") + slot["name"].toString()
                              : "Add an effect";
        return strip.cell(k);
    }
    if (strip.add.contains(point)) {
        hint = row->firstEmpty(insertOffset) < 0 ? "Manage effects" : "Add an effect";
        return strip.add;
    }
    cursor = MouseCursor::NormalCursor;
    return {};
}

int Workspace::destination(Point<int> point) const {
    const auto* row = mixRowAt(point);
    if (!row || dragging.getParent() != row->track) {
        return -1;
    }
    const Strip strip(row->bounds);
    const int k = strip.indexAt(point);
    return k < 0 ? -1 : k + row->offset(insertOffset);
}

void Workspace::finishEffect(const MouseEvent& e) {
    const auto track = dragging.getParent();
    const int index = destination(e.getPosition());
    if (index < 0 || track.getParent() != session.project()) {
        return;
    }
    if (!effectDelta && e.getDistanceFromDragStart() < 4 && index == original) {
        send(object({ { "type", "bypassEffect" }, { "trackId", track["id"] },
                { "slotId", dragging["id"] }, { "bypass", !(bool) dragging["bypass"] } }));
    } else if (index != original) {
        send(object({ { "type", "moveEffect" }, { "trackId", track["id"] },
                { "slotId", dragging["id"] }, { "insertIndex", index } }));
    }
}

PopupMenu Workspace::effectMenu(Tree slot) {
    PopupMenu items;
    const auto id = slot.getParent()["id"];
    const auto effect = slot["id"];
    items.addItem("Open editor", [this, effect] {
        send(object({ { "type", "openPluginEditor" }, { "slotId", effect } }));
    });
    items.addItem("Remove", [this, id, effect] {
        send(object({ { "type", "removeEffect" }, { "trackId", id }, { "slotId", effect } }));
    });
    return items;
}

bool Workspace::mixerDown(const MouseEvent& event) {
    const auto p = event.getPosition();
    const auto* row = mixRowAt(p);
    if (!row) {
        return false;
    }
    auto track = row->track;
    const Strip strip(row->bounds);
    if (strip.fader.contains(p)) {
        if (event.getNumberOfClicks() == 2) {
            setMix(track, "gain", 0.);
            return true;
        }
        dragging = track;
        gesture = Gesture::Gain;
        original = track["gain"];
        dragValue = original;
        return true;
    }
    if (strip.add.contains(p)) {
        const int empty = row->firstEmpty(insertOffset);
        if (empty >= 0) {
            pluginMenu(track, true, p, empty);
        } else {
            PopupMenu items;
            for (auto slot : row->slots) {
                if (slot.isValid()) {
                    items.addSubMenu(slot["name"].toString(), effectMenu(slot));
                }
            }
            menu(items, p);
        }
        return true;
    }
    const int k = strip.indexAt(p);
    if (k < 0) {
        return false;
    }
    const int index = k + row->offset(insertOffset);
    auto slot = row->slots[index];
    if (!slot.isValid()) {
        pluginMenu(track, true, p, index);
    } else if (event.mods.isPopupMenu()) {
        auto items = effectMenu(slot);
        menu(items, p);
    } else {
        dragging = slot;
        gesture = Gesture::Effect;
        original = index;
        effectTarget = index;
        effectDelta.reset();
    }
    return true;
}

}
