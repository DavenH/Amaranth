#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

namespace {

struct Strip {
    using Box = Rectangle<int>;

    Strip(Box bounds, bool tall) {
        auto area = bounds.reduced(9, 6);
        name = area.removeFromTop(25);
        instrument = area.removeFromTop(26).reduced(0, 1);
        inserts = area.removeFromTop(tall ? 130 : 52);
        add = area.removeFromTop(26).reduced(0, 2);
        auto buttons = area.removeFromTop(30).reduced(0, 3);
        const int width = jlimit(19, 25, (buttons.getWidth() - 54) / 3);
        mute = buttons.removeFromLeft(width).reduced(1);
        solo = buttons.removeFromLeft(width).reduced(1);
        automate = buttons.removeFromLeft(width).reduced(1);
        pan = buttons;
        value = area.removeFromBottom(21);
        fader = area.withSizeKeepingCentre(86, area.getHeight() - 8);
        meter = fader.removeFromRight(22);
    }

    Box name, instrument, inserts, add, mute, solo, automate, pan, fader, meter, value;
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
    auto area = mixer.withTrimmedTop(bar);
    const int visible = jmax(1, area.getWidth() / 130 - 1);
    firstStrip = jlimit(0, jmax(0, (int) tracks.size() - visible), firstStrip);
    const int count = mode == Mode::Mixer ? jmin(visible, (int) tracks.size()) : (selectedTrack().isValid() ? 1 : 0);
    const int width = area.getWidth() / (count + 1);
    for (int i = 0; i < count; ++i) {
        auto track = mode == Mode::Mixer ? tracks[(size_t) (i + firstStrip)] : selectedTrack();
        strips.emplace_back(track, area.removeFromLeft(width));
    }
    strips.emplace_back(find(session.project(), "master"), area);
}

void Workspace::meter(Graphics& g, Tree track, Area bounds) {
    auto id = track["id"].toString();
    int width = (bounds.getWidth() - 2) / 2;
    for (int ch = 0; ch < 2; ++ch) {
        auto rail = bounds.withWidth(width).translated((width + 2) * ch, 0);
        g.setColour(Colour(0xff0b1015));
        g.fillRect(rail);
        const float db = Decibels::gainToDecibels(session.audio().peak(id, ch));
        const float level = jlimit(0.f, 1.f, (db + 48) / 51);
        g.setColour(db > 0 ? Palette::destructive : db > -4 ? Palette::copper : Palette::periwinkle);
        g.fillRect(rail.removeFromBottom(roundToInt(level * rail.getHeight())));
    }
}

void Workspace::paintMixer(Graphics& g) {
    g.setColour(Palette::surface);
    g.fillRect(mixer);
    g.setColour(Palette::text);
    g.setFont(FontOptions(14.f, Font::bold));
    g.drawText("Mixer", mixer.withHeight(bar).reduced(11, 0), Justification::centredLeft);
    for (auto& strip : strips) {
        paintStrip(g, strip.first, strip.second);
    }
}

void Workspace::paintStrip(Graphics& g, Tree track, Area area) {
    Strip s(area, mode == Mode::Side || mode == Mode::Roll);
    const auto tint = colour(track);
    const bool master = track.hasType("master");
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
    g.setFont(FontOptions(13.f));
    auto button = [&](Area bounds, String title, Colour ink, bool active = false) {
        g.setColour(active ? Palette::areaSelection : Palette::raisedSurface);
        g.fillRoundedRectangle(bounds.toFloat(), 3.f);
        g.setColour(ink);
        g.drawText(title, bounds.reduced(3, 0), Justification::centred);
    };
    const auto synth = track.getChildWithName("instrument");
    const bool missing = synth.isValid() && !session.busy() && !session.audio().plugin(synth["id"]);
    button(s.instrument, master ? "Stereo out" : synth.getProperty("name", "Instrument...").toString(),
            missing ? Palette::destructive : tint);
    auto list = effects(track);
    int start = jlimit(0, jmax(0, list.size() - s.inserts.getHeight() / 26), insertOffset);
    for (int i = start; i < list.size() && !s.inserts.isEmpty(); ++i) {
        auto slot = list[i];
        auto row = s.inserts.removeFromTop(26).reduced(0, 1);
        auto bypass = row.removeFromLeft(24);
        const bool enabled = !(bool) slot["bypass"];
        button(bypass, enabled ? juce::String::fromUTF8("●") : juce::String::fromUTF8("○"), enabled ? Palette::focus : Palette::mutedText);
        button(row, slot["name"].toString(), session.audio().plugin(slot["id"])
                ? enabled ? Palette::text : Palette::mutedText : Palette::destructive);
    }
    button(s.add, "Add FX", Palette::mutedText);
    if (!master) {
        button(s.mute, "M", Palette::text, track["mute"]);
        button(s.solo, "S", Palette::text, track["solo"]);
        paintAutomate(g, s.automate, tint);
    }
    const double pan = gesture == Gesture::Pan && dragging == track ? dragValue : (double) track["pan"];
    const double gain = gesture == Gesture::Gain && dragging == track ? dragValue : (double) track["gain"];
    const auto dial = s.pan.removeFromRight(23).toFloat().reduced(2);
    g.setColour(Palette::strongBorder);
    g.drawEllipse(dial, 1.6f);
    g.setColour(Palette::text);
    auto centre = dial.getCentre();
    g.drawLine({ centre, centre.getPointOnCircumference(8.f, (float) pan * 2.4f) }, 2.f);
    g.drawText(pan == 0 ? "C" : String(roundToInt(std::abs(pan) * 100)) + (pan < 0 ? "L" : "R"),
            s.pan.reduced(3, 0), Justification::centredRight);
    meter(g, track, s.meter);
    const int x = s.fader.getX() + 15;
    auto y = [&](double db) { return s.fader.getY() + roundToInt((6 - db) * s.fader.getHeight() / 66); };
    g.setColour(Palette::canvasBackground);
    g.fillRect(x - 2, s.fader.getY(), 5, s.fader.getHeight());
    g.setFont(FontOptions(11.f));
    for (int db : { 6, 0, -12, -24, -36, -48, -60 }) {
        if (db == 6 && s.fader.getHeight() < 150) {
            continue;
        }
        g.setColour(Palette::mutedText);
        g.drawText(String(db), x + 14, y(db) - 7, 28, 14, Justification::centredRight);
        g.setColour(Palette::border);
        g.fillRect(x - 9, y(db), 18, 1);
    }
    const int handle = y(jmax(-60., gain));
    g.setColour(Palette::strongBorder);
    g.fillRoundedRectangle(x - 13.f, handle - 8.f, 26.f, 16.f, 2.f);
    g.setColour(Palette::canvasBackground);
    g.fillRect(x - 13, handle - 1, 26, 2);
    g.setFont(FontOptions(13.f));
    g.setColour(Palette::text);
    g.drawText(String(gain, 1) + " dB", s.value, Justification::centred);
}

void Workspace::setMix(Tree track, const String& key, var value) {
    String name = "set" + key.substring(0, 1).toUpperCase() + key.substring(1);
    send(object({ { "type", key == "gain" ? String("setTrackGain") : name },
            { "trackId", track["id"] }, { Identifier(key), value } }));
}

Workspace::Area Workspace::mixerAutomationAt(Point<int> point) const {
    for (const auto& [track, area] : strips) {
        if (!track.hasType("master") && area.contains(point)) {
            const auto button = Strip(area, mode == Mode::Side || mode == Mode::Roll).automate;
            if (button.contains(point)) {
                return button;
            }
        }
    }
    return {};
}

void Workspace::mixerDown(Point<int> p, bool popup) {
    for (auto& [track, area] : strips) {
        if (!area.contains(p)) {
            continue;
        }
        Strip s(area, mode == Mode::Side || mode == Mode::Roll);
        Tree slot;
        if (s.instrument.contains(p) && !track.hasType("master")) {
            slot = track.getChildWithName("instrument");
            if (popup || !slot.isValid()) {
                pluginMenu(track, false, p);
                return;
            }
        } else if (s.add.contains(p)) {
            pluginMenu(track, true, p);
        } else if (s.inserts.contains(p)) {
            auto list = effects(track);
            int start = jlimit(0, jmax(0, list.size() - s.inserts.getHeight() / 26), insertOffset);
            const int index = start + (p.y - s.inserts.getY()) / 26;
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
            if (p.x - s.inserts.getX() < 24) {
                send(object({ { "type", "bypassEffect" }, { "trackId", track["id"] },
                        { "slotId", slot["id"] }, { "bypass", !(bool) slot["bypass"] } }));
                return;
            }
        } else if (s.automate.contains(p) && !track.hasType("master")) {
            automate(track, s.automate);
        } else if ((s.mute.contains(p) || s.solo.contains(p)) && !track.hasType("master")) {
            const String key = s.mute.contains(p) ? "mute" : "solo";
            setMix(track, key, !(bool) track[key]);
        } else if (s.pan.contains(p) || s.fader.contains(p)) {
            dragging = track;
            gesture = s.pan.contains(p) ? Gesture::Pan : Gesture::Gain;
            original = track[gesture == Gesture::Pan ? "pan" : "gain"];
            dragValue = original;
        }
        if (slot.isValid()) {
            send(object({ { "type", "openPluginEditor" }, { "slotId", slot["id"] } }));
        }
        return;
    }
}

}
