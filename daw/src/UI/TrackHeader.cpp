#include "UI/TrackHeader.h"
#include "UI/Palette.h"

namespace Daw {

using namespace juce;

TrackHeader::TrackHeader(Box row) {
    meter = row.withHeight(meterHeight);
    const int gap = jlimit(2, 8, (row.getHeight() - 44) / 3);
    const int y = row.getCentreY() - gap / 2 - 20 + 1;
    mute = { row.getX() + 12, y, 21, 20 };
    solo = mute.translated(0, 20 + gap);
    gain = row.removeFromRight(58).withSizeKeepingCentre(56, jlimit(46, 56, row.getHeight() - 10));
    signal = mute.withX(row.getRight() - 25).withWidth(24);
    automate = signal.translated(-27, 0);
    title = mute.withRight(automate.getX() - 4).withLeft(mute.getRight() + 7);
    effects = title.withY(solo.getY()).withRight(row.getRight() - 2);
}

Font TrackHeader::font(float height, bool bold) {
    Font result(FontOptions(height, bold ? Font::bold : Font::plain));
    result.setHorizontalScale(1.08f);
    return result;
}

static Font titleFont() {
    return FontOptions(16.f, Font::bold);
}

TrackHeader::Box TrackHeader::instrument(Tree track) const {
    const int width = GlyphArrangement::getStringWidthInt(titleFont(), track["name"].toString());
    return title.withTrimmedLeft(jmin(width + 12, title.getWidth() * 3 / 5));
}

SignalMode TrackHeader::nextSignal(SignalMode mode, bool reverse) {
    switch (mode) {
        case SignalMode::Off:      return reverse ? SignalMode::Spectrum : SignalMode::Waveform;
        case SignalMode::Waveform: return reverse ? SignalMode::Off : SignalMode::Spectrum;
        case SignalMode::Spectrum: return reverse ? SignalMode::Waveform : SignalMode::Off;
    }
    return SignalMode::Off;
}

TrackHeader::Box TrackHeader::hover(Point<int> p, Tree track, SignalMode next, String& hint,
        MouseCursor& cursor) const {
    cursor = MouseCursor::PointingHandCursor;
    if (signal.contains(p)) {
        switch (next) {
            case SignalMode::Off:      hint = "Hide signal"; break;
            case SignalMode::Waveform: hint = "Waveform density"; break;
            case SignalMode::Spectrum: hint = "Live spectrum"; break;
        }
        return signal;
    }
    const bool master = track.hasType("master");
    if (automate.contains(p) && (!master || track.getChildWithName("effect").isValid())) {
        hint = master ? "Automate master effect" : (bool) track["audio"]
                ? "Automate track or effect" : "Automate track, plugin or MIDI controller";
        return automate;
    }
    if (!master) {
        if (mute.contains(p) || solo.contains(p)) {
            return mute.contains(p) ? mute : solo;
        }
        if (title.contains(p)) {
            const auto plugin = instrument(track);
            if (plugin.contains(p)) {
                const auto slot = instrumentSlot(track);
                const String name = slot["name"];
                if ((bool) track["audio"]) {
                    hint = "Import audio";
                } else if (GlyphArrangement::getStringWidthInt(font(13.f), name) > plugin.getWidth()) {
                    hint = name;
                }
                if (track.hasProperty("instrumentId")) {
                    const int pair = track["outputPair"];
                    hint += "   MIDI " + track.getProperty("channel", 1).toString()
                            + "   Out " + String(2 * pair - 1) + "/" + String(2 * pair);
                }
                return plugin;
            }
            const auto label = title.withRight(plugin.getX() - 10);
            const String name = track["name"];
            if (GlyphArrangement::getStringWidthInt(titleFont(), name) > label.getWidth()) {
                cursor = MouseCursor::NormalCursor;
                hint = name;
                return label;
            }
        }
    }
    cursor = MouseCursor::NormalCursor;
    return {};
}

static void paintSignal(Graphics& g, Rectangle<int> bounds, const Theme& palette, SignalMode mode, bool hover) {
    static const Path wave = Drawable::parseSVGPath("M2 7 V9 M5 5 V11 M8 2 V14 M11 4 V12 M14 6.5 V9.5");
    static const Path bars = Drawable::parseSVGPath("M2 8 V13 M5 3 V13 M8 6 V13 M11 10 V13 M14 7 V13");
    if (hover) {
        g.setColour(palette.areaSelection);
        g.fillRoundedRectangle(bounds.toFloat(), 3.f);
    }
    g.setColour(mode == SignalMode::Off && !hover ? palette.mutedText : palette.text);
    const auto centre = bounds.toFloat().getCentre();
    g.strokePath(mode == SignalMode::Spectrum ? bars : wave,
            PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded),
            AffineTransform::translation(centre.x - 8.f, centre.y - 8.f));
}

void TrackHeader::paint(Graphics& g, Tree track, const Theme& palette, Colour tint, SignalMode mode,
        Box hovered, bool missing) const {
    paintSignal(g, signal, palette, mode, signal == hovered);
    g.setFont(titleFont());
    if (track.hasType("master")) {
        g.setColour(tint);
        g.drawText("Master", title, Justification::centredLeft);
        if (track.getChildWithName("effect").isValid()) {
            paintButtons(g, track, palette, tint, hovered);
        }
        return;
    }
    const auto plugin = instrument(track);
    g.setColour(palette.text);
    g.drawText(track["name"].toString(), title.withRight(plugin.getX() - 10), Justification::centredLeft);
    g.setColour(palette.strongBorder);
    g.fillRect(plugin.getX() - 6, plugin.getCentreY() - 6, 1, 12);
    const auto slot = instrumentSlot(track);
    const String fallback = (bool) track["room"] ? "Reverb return" : (bool) track["studioKit"] ? "Kit" : "+ Plugin";
    const String label = (bool) track["audio"] ? String("Audio") : slot.getProperty("name", fallback).toString();
    g.setFont(font(13.f));
    g.setColour(missing ? palette.destructive : hovered == plugin ? palette.text : palette.mutedText);
    g.drawText(label, plugin, Justification::centredLeft);

    paintButtons(g, track, palette, tint, hovered);
}

void TrackHeader::paintButtons(Graphics& g, Tree track, const Theme& palette, Colour tint, Box hovered) const {
    g.setFont(font(12.f, true));
    for (auto button : { mute, solo, automate }) {
        if (track.hasType("master") && button != automate) {
            continue;
        }
        const bool active = button != automate && (bool) track[button == mute ? "mute" : "solo"];
        g.setColour(active ? palette.areaSelection : hovered == button ? tint.withAlpha(0.22f) : palette.raisedSurface);
        g.fillRoundedRectangle(button.toFloat(), 3.f);
        if (button != automate) {
            g.setColour(active ? palette.inkOn(palette.areaSelection) : palette.text);
            g.drawText(button == mute ? "M" : "S", button, Justification::centred);
        }
    }
    g.setColour(tint);
    const auto centre = automate.toFloat().getCentre();
    const auto a = centre.translated(-5.f, 3.f);
    const auto b = centre.translated(5.f, -3.f);
    g.drawLine({ a, b }, 1.6f);
    for (const auto point : { a, b }) {
        g.fillEllipse(point.x - 2.f, point.y - 2.f, 4.f, 4.f);
    }
}

}
