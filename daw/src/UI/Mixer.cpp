#include "UI/Workspace.h"
#include "UI/TrackHeader.h"
#include "Project/Connection.h"

namespace Daw {

using namespace juce;

namespace {

constexpr double floorDb = -60.;
constexpr double ceilingDb = 6.;

const auto dialRange = [] {
    NormalisableRange<double> range(floorDb, ceilingDb);
    range.setSkewForCentre(-10.);
    return range;
}();

struct Strip : TrackHeader {
    Strip(Box area, const std::vector<int>& widths, int offset) : TrackHeader(area) {
        int count = effectSlotCount;
        while (count > 0 && widths[offset + count - 1] == 0) {
            --count;
        }
        constexpr int addWidth = 39;
        const int emptyCount = effectSlotCount - count;
        int available = effects.getWidth() - jmax(addWidth, emptyCount * 16);
        auto space = effects;
        for (int i = 0; i < count; ++i) {
            const int preferred = jmax(44, widths[offset + i] + 29);
            const int width = jmin(preferred, available / (count - i));
            cells[i] = space.removeFromLeft(width);
            available -= width;
        }
        add = space.withWidth(addWidth);
        for (int i = count; i < effectSlotCount; ++i) {
            cells[i] = space.removeFromLeft(space.getWidth() / (effectSlotCount - i));
        }
    }

    static Box link(Box bounds, Tree slot) {
        return Connection::native(slot) && bounds.getWidth() >= 52
                ? bounds.removeFromRight(24) : Box();
    }

    static Box body(Box bounds) { return bounds.withTrimmedLeft(18); }
    static Box label(Box bounds, Box link) {
        return body(bounds).withTrimmedRight(link.isEmpty() ? 6 : link.getWidth() + 1);
    }
    static Box toggle(Box bounds) { return bounds.removeFromLeft(18); }
    Box cell(int index) const { return cells[index]; }

    int indexAt(Point<int> point) const {
        for (int i = 0; i < effectSlotCount; ++i) {
            if (cells[i].contains(point)) {
                return i;
            }
        }
        return -1;
    }

    Box add;
    std::array<Box, effectSlotCount> cells;
};

void paintLevel(Graphics& g, Rectangle<int> meter, const Theme& palette, Colour tint, float peak) {
    const auto db = jlimit(floorDb, ceilingDb, (double) Decibels::gainToDecibels(peak));
    const auto scale = (double) meter.getWidth() / (ceilingDb - floorDb);
    g.setColour(palette.border);
    g.fillRect(meter.withHeight(1));
    meter.setWidth(roundToInt((db - floorDb) * scale));
    g.setColour(tint);
    g.fillRect(meter.removeFromLeft(roundToInt(-floorDb * scale)));
    g.setColour(palette.destructive);
    g.fillRect(meter);
}

void paintGain(Graphics& g, Rectangle<int> area, const Theme& palette, Colour tint, double gain, bool active) {
    const auto label = area.removeFromBottom(14);
    const auto radius = area.getHeight() * 0.5f - 2.f;
    TrackHeader::paintGainDial(g, area.toFloat().getCentre(), radius, palette, tint, gain, active);
    g.setFont(TrackHeader::font(12.f));
    g.setColour(palette.text);
    g.drawText(String(gain, 1) + " dB", label, Justification::centred);
}

void paintPower(Graphics& g, Rectangle<int> bounds, Colour ink) {
    const auto c = bounds.toFloat().getCentre();
    Path power;
    power.addCentredArc(c.x, c.y, 4.f, 4.f, 0.f, 0.75f, MathConstants<float>::twoPi - 0.75f, true);
    power.startNewSubPath(c.x, c.y - 5.f);
    power.lineTo(c.x, c.y - 1.f);
    g.setColour(ink);
    g.strokePath(power, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded));
}

void paintCell(Graphics& g, Rectangle<int> bounds, Tree slot, const Theme& palette, Colour tint,
        Rectangle<int> hovered, bool missing, Colour peer, bool expanded) {
    const auto link = Strip::link(bounds, slot);
    const auto toggle = Strip::toggle(bounds);
    const bool bypassed = slot["bypass"];
    const auto ink = missing ? palette.destructive : bypassed ? palette.mutedText : tint;
    g.setColour(hovered == bounds ? palette.areaSelection : palette.raisedSurface);
    g.fillRoundedRectangle(bounds.withTrimmedRight(3).toFloat(), 3.f);
    paintPower(g, toggle, hovered == toggle ? palette.text : ink);
    g.setColour(bypassed || missing ? ink : palette.text);
    String text = slot["name"];
    if (!link.isEmpty() && expanded && !Connection::send(slot)) {
        text += juce::String::fromUTF8(" · ") + Connection::label(slot);
    }
    g.drawText(text, Strip::label(bounds, link), Justification::centredLeft);
    if (!link.isEmpty()) {
        static const auto chain = Drawable::parseSVGPath("M6 10H14 M7 6H5A4 4 0 0 0 5 14H7 M13 6H15A4 4 0 0 1 15 14H13");
        g.setColour(hovered == link ? palette.text : missing || bypassed ? ink : peer);
        g.strokePath(chain, PathStrokeType(1.8f, PathStrokeType::curved, PathStrokeType::rounded),
                AffineTransform::scale(.8f).translated(link.getCentreX() - 10.f, link.getCentreY() - 8.f));
    }
}

}

void TrackHeader::paintGainDial(Graphics& g, Point<float> centre, float radius, const Theme& palette,
        Colour tint, double gain, bool active) {
    const auto pi = MathConstants<float>::pi;
    const Slider::RotaryParameters arc { pi * 1.25f, pi * 2.75f, true };
    const auto position = (float) dialRange.convertTo0to1(jlimit(floorDb, ceilingDb, gain));
    paintRotary(g, centre, radius, position, arc,
            palette.border, tint, palette.text, palette.raisedSurface, active);
}

void Workspace::layoutMixer() {
    strips.clear();
    maxOffset = 0;
    if (mixer.isEmpty()) {
        return;
    }
    const auto font = TrackHeader::font(12.f);
    auto append = [&](Tree track, Area row) {
        auto area = row.withX(mixer.getX()).withWidth(mixer.getWidth());
        auto& strip = strips.emplace_back(MixRow { track, area, effectSlots(track), {} });
        maxOffset = jmax(maxOffset, (int) strip.slots.size() - effectSlotCount);
        strip.slots.resize(jmax((size_t) effectSlotCount, strip.slots.size()));
        strip.labelWidths.reserve(strip.slots.size());
        for (auto slot : strip.slots) {
            String name = slot["name"];
            if (Connection::native(slot) && mode == Mode::Mixer && !Connection::send(slot)) {
                name += juce::String::fromUTF8(" · ") + Connection::label(slot);
            }
            const int extra = Connection::native(slot) ? 22 : 0;
            strip.labelWidths.push_back(slot.isValid()
                    ? jmax(1, GlyphArrangement::getStringWidthInt(font, name) + extra) : 0);
        }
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
        const auto peak = jmax(session.audio().peak(id, 0), session.audio().peak(id, 1));
        if (strip.peak != peak) {
            strip.peak = peak;
            repaint(TrackHeader(strip.bounds).meter);
        }
    }
    for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
        auto& lane = rows[i];
        if (lane.values) {
            const int value = lane.values->valueAt(displayPosition.beat * 60. / lane.tempo);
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
    const int mid = area.getCentreY();
    const bool last = i + 1 == (int) rows.size() || rows[i + 1].track != lane.track;
    g.setColour(palette.strongBorder);
    g.fillRect(22, area.getY(), 1, last ? mid - area.getY() : area.getHeight());
    g.fillRect(22, mid, 19, 1);
    g.setColour(tint);
    g.fillEllipse(38.f, mid - 2.5f, 6.f, 6.f);

    area = area.withTrimmedLeft(52).withTrimmedRight(32);
    g.setFont(TrackHeader::font(13.f, true));
    g.setColour(palette.text);
    g.drawText(String(lane.value), area.removeFromRight(35), Justification::centredRight);
    if (isParameterLane(lane.controller)) {
        g.drawText(lane.parameterLabel, area, Justification::centredLeft);
        return;
    }
    const auto name = controllerLabel(lane.controller, true);
    if (name.startsWith("CC ")) {
        g.drawText(controllerLabel(lane.controller), area, Justification::centredLeft);
        return;
    }
    g.drawText(name, area, Justification::centredLeft);
    if (!isMixLane(lane.controller)) {
        g.setColour(palette.mutedText);
        g.setFont(TrackHeader::font(12.f));
        g.drawText("CC " + String(lane.controller), area.withTrimmedLeft(100), Justification::centredLeft);
    }
}

void Workspace::paintStrip(Graphics& g, const MixRow& row) {
    auto track = row.track;
    const auto tint = colour(track);
    const int offset = row.offset(insertOffset);
    const Strip strip(row.bounds, row.labelWidths, offset);
    if (g.clipRegionIntersects(strip.meter)) {
        paintLevel(g, strip.meter, palette, tint, row.peak);
    }
    if (g.clipRegionIntersects(strip.gain)) {
        const bool moving = gesture == Gesture::Gain && dragging == track;
        paintGain(g, strip.gain, palette, tint, moving ? dragValue : (double) track["gain"],
                moving || controlHover == strip.gain);
    }
    if (!g.clipRegionIntersects(strip.effects.expanded(0, 3))) {
        return;
    }
    g.setFont(TrackHeader::font(12.f));
    std::array<Tree, effectSlotCount> cells;
    std::copy_n(row.slots.begin() + offset, effectSlotCount, cells.begin());
    const int source = (int) original - offset;
    const int target = effectTarget - offset;
    const bool lifting = gesture == Gesture::Effect && effectDelta.has_value()
            && isPositiveAndBelow(source, effectSlotCount) && cells[source] == dragging;
    if (lifting && isPositiveAndBelow(target, effectSlotCount)) {
        reorderEffects(cells, source, target);
    }
    auto draw = [&](Area cell, Tree slot, Area hover) {
        const bool native = Connection::native(slot);
        const auto peer = native ? Connection::peer(slot) : Tree();
        const bool missing = native ? !Connection::available(peer, slot) : !session.busy() && !session.audio().plugin(slot["id"]);
        paintCell(g, cell, slot, palette, tint, hover, missing, native ? colour(peer) : tint, mode == Mode::Mixer);
    };
    for (int k = 0; k < effectSlotCount; ++k) {
        const auto cell = strip.cell(k);
        if (cells[k].isValid() && !(lifting && cells[k] == dragging)) {
            draw(cell, cells[k], lifting ? Area() : controlHover);
        } else if (lifting) {
            g.setColour(k == target ? palette.areaSelection : palette.border);
            g.fillRoundedRectangle(cell.withTrimmedRight(3).toFloat(), 3.f);
        }
    }
    if (lifting) {
        auto cell = strip.cell(source);
        cell.setX(jlimit(strip.effects.getX(), strip.effects.getRight() - cell.getWidth(), cell.getX() + *effectDelta));
        cell.translate(0, -3);
        g.setColour(palette.surface);
        g.fillRoundedRectangle(cell.toFloat(), 3.f);
        draw(cell, dragging, {});
    } else {
        g.setColour(controlHover == strip.add ? palette.areaSelection : palette.raisedSurface);
        g.fillRoundedRectangle(strip.add.toFloat(), 3.f);
        g.setColour(palette.text);
        g.drawText(row.firstEmpty(insertOffset) < 0 ? "..." : "+ FX", strip.add, Justification::centred);
    }
}

void Workspace::dragGain(const MouseEvent& e) {
    const double delta = -e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.025 : 0.25);
    dragValue = jlimit(floorDb, ceilingDb, original + delta);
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

Workspace::Area Workspace::mixerControlAt(Point<int> point, bool reverse, String& hint, MouseCursor& cursor) const {
    const auto* row = mixRowAt(point);
    if (!row) {
        return {};
    }
    const Strip strip(row->bounds, row->labelWidths, row->offset(insertOffset));
    if (strip.gain.contains(point)) {
        cursor = MouseCursor::UpDownResizeCursor;
        return strip.gain;
    }
    cursor = MouseCursor::PointingHandCursor;
    if (strip.add.contains(point)) {
        if (row->firstEmpty(insertOffset) < 0) {
            hint = "Manage effects";
        }
        return strip.add;
    }
    const int k = strip.indexAt(point);
    if (k >= 0) {
        auto slot = row->slots[row->offset(insertOffset) + k];
        const auto cell = strip.cell(k);
        if (slot.isValid()) {
            if (strip.toggle(cell).contains(point)) {
                hint = ((bool) slot["bypass"] ? "Enable " : "Bypass ") + slot["name"].toString();
                return strip.toggle(cell);
            }
            const auto link = Strip::link(cell, slot);
            if (link.contains(point)) {
                hint = (Connection::send(slot) ? "Send to " : "Listening to ") + Connection::label(slot);
                return link;
            }
            const String name = slot["name"];
            const int width = Strip::label(cell, link).getWidth();
            if (GlyphArrangement::getStringWidthInt(TrackHeader::font(12.f), name) > width) {
                hint = name;
            }
            // Hover paints the whole chip. Invalidate the power and link backgrounds too.
            return cell;
        }
    }
    const auto next = TrackHeader::nextSignal(signalMode(row->track["id"]), reverse);
    return strip.hover(point, row->track, next, hint, cursor);
}

int Workspace::destination(Point<int> point) const {
    const auto* row = mixRowAt(point);
    if (!row || dragging.getParent() != row->track) {
        return -1;
    }
    const Strip strip(row->bounds, row->labelWidths, row->offset(insertOffset));
    const int k = strip.indexAt(point);
    return k < 0 ? -1 : k + row->offset(insertOffset);
}

void Workspace::finishEffect(const MouseEvent& e) {
    const auto track = dragging.getParent();
    if (track.getParent() != session.project()) {
        return;
    }
    const auto point = e.getPosition();
    if (effectDelta) {
        const int index = destination(point);
        if (index >= 0 && index != original) {
            send(object({ { "type", "moveEffect" }, { "trackId", track["id"] },
                    { "slotId", dragging["id"] }, { "insertIndex", index } }));
        }
        return;
    }
    const auto* row = mixRowAt(point);
    if (!row || row->track != track) {
        return;
    }
    const Strip strip(row->bounds, row->labelWidths, row->offset(insertOffset));
    const int k = strip.indexAt(point);
    if (k < 0 || k + row->offset(insertOffset) != original || row->slots[(int) original] != dragging) {
        return;
    }
    const auto cell = strip.cell(k);
    if (gesture == Gesture::Bypass && strip.toggle(cell).contains(point)) {
        send(object({ { "type", "bypassEffect" }, { "trackId", track["id"] },
                { "slotId", dragging["id"] }, { "bypass", !(bool) dragging["bypass"] } }));
    } else if (gesture == Gesture::Effect && e.getDistanceFromDragStart() < 4 && strip.body(cell).contains(point)) {
        openEffect(dragging);
    }
}

PopupMenu Workspace::effectMenu(Tree slot) {
    PopupMenu items;
    const auto id = slot.getParent()["id"];
    const auto effect = slot["id"];
    items.addItem("Open editor", [this, slot] { openEffect(slot); });
    if (Connection::native(slot)) {
        items.addSubMenu("Connection", sourceMenu(slot.getParent(), slot["connection"], slot, -1));
    } else {
        addRelinkMenu(items, slot);
    }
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
    const Strip strip(row->bounds, row->labelWidths, row->offset(insertOffset));
    if (strip.gain.contains(p)) {
        if (event.mods.isPopupMenu() && track.hasType("track")) {
            PopupMenu items;
            items.addSubMenu("Link gain", sourceMenu(track, "link", {}, -1));
            menu(items, p);
            return true;
        }
        if (event.getNumberOfClicks() == 2) {
            if ((double) track["gain"] != 0.) {
                setMix(track, "gain", 0.);
            }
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
    const auto cell = strip.cell(k);
    if (!slot.isValid()) {
        return false;
    }
    const bool toggle = strip.toggle(cell).contains(p);
    if (event.mods.isPopupMenu()) {
        auto items = effectMenu(slot);
        menu(items, p);
    } else if (Strip::link(cell, slot).contains(p)) {
        pickSource(slot, p);
    } else {
        dragging = slot;
        gesture = toggle ? Gesture::Bypass : Gesture::Effect;
        original = index;
        effectTarget = index;
        effectDelta.reset();
    }
    return true;
}

void Workspace::finishConnection(Point<int> p) {
    auto* target = mixRowAt(p);
    if (!target || target->track == dragging || !target->track.hasType("track")) {
        return;
    }
    const int offset = target->offset(insertOffset);
    const Strip strip(target->bounds, target->labelWidths, offset);
    const int k = strip.indexAt(p);
    auto slot = k < 0 ? Tree() : target->slots[k + offset];
    if (Connection::native(slot) && !Connection::send(slot)) {
        connectChannel(target->track, slot["connection"], dragging, -1, slot, -1);
    } else {
        connectChannel(target->track, "duck", dragging, -1, {}, -1);
    }
}

void Workspace::paintConnection(Graphics& g) {
    const bool moving = gesture == Gesture::Connect;
    if ((!moving && controlHover.isEmpty()) || (moving && !mixer.contains(connectionPoint))) {
        return;
    }
    Tree peer = moving ? dragging : Tree();
    auto end = moving ? connectionPoint : controlHover.getCentre();
    if (!moving) {
        const auto* row = mixRowAt(end);
        if (!row || controlHover.isEmpty()) {
            return;
        }
        const int offset = row->offset(insertOffset);
        const Strip strip(row->bounds, row->labelWidths, offset);
        const int k = strip.indexAt(end);
        if (k < 0 || Strip::link(strip.cell(k), row->slots[offset + k]) != controlHover) {
            return;
        }
        peer = Connection::peer(row->slots[offset + k]);
        end.x = controlHover.getRight();
    }
    for (const auto& row : strips) {
        if (row.track != peer) {
            continue;
        }
        const Point<float> start((float) row.bounds.getRight(), (float) row.bounds.getCentreY());
        g.setColour(colour(peer));
        g.drawRect(row.bounds.reduced(1), 2);
        Path path;
        path.startNewSubPath(start);
        path.cubicTo(start.x + 22, start.y, start.x + 22, end.y, (float) end.x, (float) end.y);
        g.strokePath(path, PathStrokeType(1.5f));
        return;
    }
}

}
