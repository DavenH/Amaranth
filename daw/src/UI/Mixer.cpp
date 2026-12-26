#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

namespace {

constexpr int insertHeight = 24;
constexpr int bypassWidth = 18;
constexpr double floorDb = -60.;
constexpr double ceilingDb = 6.;

int levelY(Rectangle<int> rail, double db) {
    return roundToInt(jmap(jlimit(floorDb, ceilingDb, db), floorDb, ceilingDb,
            (double) rail.getBottom(), (double) rail.getY()));
}

struct Strip {
    using Box = Rectangle<int>;

    Strip(Box bounds, int rows) {
        auto area = bounds.reduced(4, 6);
        name = area.removeFromTop(25);
        inserts = area.removeFromTop(rows * insertHeight);
        add = area.removeFromTop(22);
        value = area.removeFromBottom(21);
        fader = area.withSizeKeepingCentre(64, area.getHeight());
        meter = fader.reduced(19, 12);
    }

    int firstEffect(int count, int offset) const {
        return jlimit(0, jmax(0, count - inserts.getHeight() / insertHeight), offset);
    }

    int effectIndex(int count, int offset, int y) const {
        return firstEffect(count, offset) + (y - inserts.getY()) / insertHeight;
    }

    Box name, inserts, add, fader, meter, value;
};

Array<Tree> effects(Tree track) {
    Array<Tree> list;
    for (auto child : track) {
        if (child.hasType("effect")) {
            list.add(child);
        }
    }
    return list;
}

}

void Workspace::layoutMixer() {
    strips.clear();
    const bool paging = mode == Mode::Mixer && (int) tracks.size() > mixerTracks;
    previousStrip.setVisible(paging);
    nextStrip.setVisible(paging);
    if (mixer.isEmpty()) {
        return;
    }
    auto area = mixer.withTrimmedTop(bar);
    const int visible = jmax(1, area.getWidth() / stripWidth - 1);
    firstStrip = jlimit(0, jmax(0, (int) tracks.size() - visible), firstStrip);
    const int count = mode == Mode::Mixer ? jmin(visible, (int) tracks.size()) : (selectedTrack().isValid() ? 1 : 0);
    previousStrip.setEnabled(firstStrip > 0);
    nextStrip.setEnabled(firstStrip + count < (int) tracks.size());
    const int width = area.getWidth() / (count + 1);
    for (int i = 0; i < count; ++i) {
        auto track = mode == Mode::Mixer ? tracks[(size_t) (i + firstStrip)] : selectedTrack();
        strips.emplace_back(track, area.removeFromLeft(width));
    }
    strips.emplace_back(find(session.project(), "master"), area);
    int longest = 0;
    const int available = jlimit(1, 5, (area.getHeight() - 178) / insertHeight);
    for (const auto& strip : strips) {
        longest = jmax(longest, effects(strip.first).size());
    }
    insertRows = jmin(available, longest);
    insertOffset = jlimit(0, longest - insertRows, insertOffset);
}

void Workspace::meter(Graphics& g, Tree track, Area bounds, const FillType& fill) {
    auto id = track["id"].toString();
    int width = (bounds.getWidth() - 2) / 2;
    for (int ch = 0; ch < 2; ++ch) {
        auto rail = bounds.withWidth(width).translated((width + 2) * ch, 0);
        g.setColour(Colour(0xff0b1015));
        g.fillRect(rail);
        const float db = Decibels::gainToDecibels(session.audio().peak(id, ch));
        const int top = levelY(rail, db);
        g.setFillType(fill);
        g.fillRect(rail.withTop(top));
        if (db > -4.f) {
            g.setColour(Palette::copper);
            g.fillRect(rail.withY(top).withBottom(levelY(rail, -4.)));
        }
        if (db > 0.f) {
            g.setColour(Palette::destructive);
            g.fillRect(rail.withY(top).withBottom(levelY(rail, 0.)));
        }
    }
}

void Workspace::paintMixer(Graphics& g) {
    g.setColour(Palette::surface);
    g.fillRect(mixer);
    g.setColour(Palette::text);
    g.setFont(FontOptions(14.f, Font::bold));
    g.drawText("Mixer", mixer.withHeight(bar).reduced(11, 0), Justification::centredLeft);
    if (previousStrip.isVisible()) {
        g.setColour(Palette::navigationAccent);
        g.setFont(FontOptions(12.f));
        const String range = String(firstStrip + 1) + "–" + String(firstStrip + mixerTracks) + " / " + String(tracks.size());
        g.drawText(range, mixer.withHeight(bar).withTrimmedLeft(72), Justification::centredLeft);
    }
    for (auto& strip : strips) {
        if (g.clipRegionIntersects(strip.second)) {
            paintStrip(g, strip.first, strip.second);
        }
    }
}

static void paintLevel(Graphics& g, Rectangle<int> rail, double gain, bool hover) {
    const int unity = levelY(rail, 0.);
    g.setColour(Palette::strongBorder);
    g.fillRect(rail.getX() - 11, unity, 6, 1);
    g.fillRect(rail.getRight() + 5, unity, 6, 1);

    const auto centre = Point<float>((float) rail.getCentreX(), (float) levelY(rail, gain));
    const auto tab = Rectangle<float>(38.f, 10.f).withCentre(centre);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(tab.expanded(1.5f).translated(0.f, 1.f), 3.f);
    const auto ivory = hover ? Colours::white : Palette::master;
    auto face = ColourGradient::vertical(ivory, tab.getY(), ivory.darker(0.14f), tab.getBottom());
    face.addColour(0.45, ivory.darker(0.25f));
    face.addColour(0.55, ivory.darker(0.32f));
    g.setGradientFill(face);
    g.fillRoundedRectangle(tab, 2.f);
    g.setColour(ivory);
    g.drawRoundedRectangle(tab.reduced(0.5f), 1.5f, 1.f);
    g.drawHorizontalLine((int) centre.y, tab.getX() + 1.f, tab.getRight() - 1.f);
}

void Workspace::paintStrip(Graphics& g, Tree track, Area area) {
    const bool master = track.hasType("master");
    Strip s(area, insertRows);
    const auto tint = colour(track);
    if (master) {
        g.setColour(Palette::masterSurface);
        g.fillRect(area);
    }
    paintTexture(g, area);
    g.setColour(Palette::border);
    g.drawVerticalLine(area.getX(), (float) area.getY(), (float) area.getBottom());
    g.setColour(tint);
    g.fillRect(area.withHeight(3));
    g.setFont(FontOptions(14.f, Font::bold));
    g.drawText(track["name"].toString(), s.name, Justification::centred);
    g.setFont(FontOptions(12.f));
    const auto mouse = getMouseXYRelative();
    auto button = [&](Area bounds, String title, Colour ink) {
        if (bounds.contains(mouse)) {
            g.setColour(Palette::raisedSurface);
            g.fillRoundedRectangle(bounds.toFloat(), 3.f);
        }
        g.setColour(ink);
        g.drawFittedText(title, bounds.reduced(1, 0), Justification::centred, 1, 0.9f);
    };
    auto list = effects(track);
    const int start = s.firstEffect(list.size(), insertOffset);
    for (int i = start; i < list.size() && !s.inserts.isEmpty(); ++i) {
        auto slot = list[i];
        auto row = s.inserts.removeFromTop(insertHeight).reduced(0, 1);
        auto bypass = row.removeFromLeft(bypassWidth);
        const bool enabled = !(bool) slot["bypass"];
        button(bypass, enabled ? juce::String::fromUTF8("●") : juce::String::fromUTF8("○"), enabled ? Palette::focus : Palette::mutedText);
        button(row, slot["name"].toString(), session.audio().plugin(slot["id"])
                ? enabled ? Palette::text : Palette::mutedText : Palette::destructive);
    }
    button(s.add, "+ FX", Palette::mutedText.brighter(0.2f));
    const double gain = gesture == Gesture::Gain && dragging == track ? dragValue : (double) track["gain"];
    g.setColour(Palette::divider);
    g.fillRoundedRectangle(s.meter.expanded(1).toFloat(), 2.f);
    g.setColour(Palette::raisedSurface);
    g.fillRect(s.meter);
    const auto rose = ColourGradient::vertical(Palette::meterRose, (float) s.meter.getY(),
            Palette::meterPlum, (float) s.meter.getBottom());
    meter(g, track, s.meter, FillType(rose));
    paintLevel(g, s.meter, gain, controlHover == s.fader || (dragging == track && gesture == Gesture::Gain));
    g.setFont(FontOptions(13.f));
    g.setColour(Palette::text);
    g.drawText(String(gain, 1) + " dB", s.value, Justification::centred);
}

void Workspace::dragGain(const MouseEvent& e) {
    const double delta = -e.getDistanceFromDragStartY() * gainPerPixel;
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

Workspace::Area Workspace::mixerControlAt(Point<int> point, String& hint, MouseCursor& cursor) const {
    for (const auto& [track, area] : strips) {
        if (!area.contains(point)) {
            continue;
        }
        Strip s(area, insertRows);
        if (s.fader.contains(point)) {
            cursor = MouseCursor::UpDownResizeCursor;
            hint = "Gain: drag vertically, Shift for fine adjustment";
            return s.fader;
        }
        if (s.add.contains(point)) {
            cursor = MouseCursor::PointingHandCursor;
            hint = "Add an effect";
            return s.add;
        }
        if (s.inserts.contains(point)) {
            auto list = effects(track);
            const int index = s.effectIndex(list.size(), insertOffset, point.y);
            if (index < list.size()) {
                hint = list[index]["name"].toString();
                cursor = MouseCursor::PointingHandCursor;
                return s.inserts;
            }
        }
    }
    return {};
}

void Workspace::mixerDown(const MouseEvent& event) {
    const auto p = event.getPosition();
    const bool popup = event.mods.isPopupMenu();
    for (auto& [track, area] : strips) {
        if (!area.contains(p)) {
            continue;
        }
        Strip s(area, insertRows);
        Tree slot;
        if (s.add.contains(p)) {
            pluginMenu(track, true, p);
        } else if (s.inserts.contains(p)) {
            auto list = effects(track);
            const int index = s.effectIndex(list.size(), insertOffset, p.y);
            if (index >= list.size()) {
                return;
            }
            slot = list[index];
            if (popup) {
                PopupMenu items;
                const auto id = track["id"];
                const auto effect = slot["id"];
                if (index > 0) {
                    items.addItem("Move up", [this, id, effect, before = list[index - 1]["id"]] {
                        send(object({ { "type", "moveEffect" }, { "trackId", id }, { "slotId", effect }, { "before", before } }));
                    });
                }
                items.addItem("Remove", [this, id, effect] {
                    send(object({ { "type", "removeEffect" }, { "trackId", id }, { "slotId", effect } }));
                });
                menu(items, p);
                return;
            }
            if (p.x - s.inserts.getX() < bypassWidth) {
                send(object({ { "type", "bypassEffect" }, { "trackId", track["id"] },
                        { "slotId", slot["id"] }, { "bypass", !(bool) slot["bypass"] } }));
                return;
            }
        } else if (s.fader.contains(p)) {
            if (event.getNumberOfClicks() == 2) {
                setMix(track, "gain", 0.);
                return;
            }
            dragging = track;
            gesture = Gesture::Gain;
            gainPerPixel = (ceilingDb - floorDb) / s.meter.getHeight();
            original = track["gain"];
            dragValue = original;
        }
        if (slot.isValid()) {
            send(object({ { "type", "openPluginEditor" }, { "slotId", slot["id"] } }));
        }
        return;
    }
}

}
