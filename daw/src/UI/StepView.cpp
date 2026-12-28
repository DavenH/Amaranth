#include "UI/StepEditor.h"
#include "UI/AudioPreview.h"
#include "Playback/StudioKit.h"
#include "UI/Icons.h"

namespace Daw {
using namespace juce;

static Colour laneColour(const Theme& theme, int row) {
    static constexpr uint32 foldTones[] {
        0xffff976e, 0xffffbe85, 0xfff5d59b, 0xff95d2bd, 0xff87bfc8, 0xff85b4e1, 0xffbbafe2, 0xffd59abc
    };
    static constexpr uint32 mesaTones[] {
        0xffae4426, 0xffae5523, 0xff935e1d, 0xff346960, 0xff276779, 0xff375775, 0xff665788, 0xff88506b
    };
    return Colour(theme.mesa ? mesaTones[row] : foldTones[row]);
}

static void paintSymbol(Graphics& g, int row, Point<float> centre) {
    static const Path paths[Kit::size] {
        Drawable::parseSVGPath("M17 9a7 7 0 1 1-14 0a7 7 0 1 1 14 0M5 14L3 18M15 14L17 18M10 10V13M9 9h2"),
        Drawable::parseSVGPath("M2 7Q10 3 18 7V14Q10 18 2 14ZM2 7Q10 11 18 7M6 9V15M14 9V15M9 6L16 2"),
        Drawable::parseSVGPath("M3 11L9 17M4 7L13 16M7 5L16 14M11 5L17 11M14 2L15 3M17 5L18 6"),
        Drawable::parseSVGPath("M2 9Q10 4 18 9ZM2 12H18M10 3V6M10 12V17M7 17H13"),
        Drawable::parseSVGPath("M2 8Q9 2 17 5ZM2 12Q10 16 18 12ZM10 2V5M10 14V18"),
        Drawable::parseSVGPath("M3 5Q10 1 17 5L15 15Q10 19 5 15ZM3 5Q10 9 17 5M8 8L9 16"),
        Drawable::parseSVGPath("M2 13Q10 9 18 13Q10 17 2 13ZM6 12L17 3M11 7L16 2"),
        Drawable::parseSVGPath("M3 12L12 3Q14 2 17 5Q19 7 17 9L8 18Q6 19 3 16Q1 14 3 12ZM5 10L10 15M10 5L15 10")
    };
    g.strokePath(paths[row], PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded),
            AffineTransform::translation(centre.x - 10.f, centre.y - 10.f));
}

void StepEditor::paintPreview(Graphics& g, const Theme& theme, const Phrase& phrase, Area area) {
    const float height = area.getHeight() / (float) Kit::size;
    const double scale = area.getWidth() / phrase.durationSeconds;
    const float width = jlimit(1.f, 10.f, (float) (scale * 11. / phrase.tempoBpm));
    for (const auto& note : phrase.notes) {
        const int row = Kit::lane(note.pitch);
        const float x = area.getX() + (float) (note.startSeconds * scale);
        g.setColour(row < 0 ? theme.mutedText : laneColour(theme, row).withAlpha(.4f + note.velocity * .0047f));
        g.fillRect(x, area.getY() + height * jmax(0, row), width, jmax(1.f, height * .7f));
    }
}

void StepEditor::paintHeader(Graphics& g) {
    g.setColour(palette.surface);
    g.fillRect(header);
    auto label = [&](Area box, const String& text, bool enabled) {
        if (enabled && box.contains(hover)) {
            g.setColour(palette.raisedSurface);
            g.fillRoundedRectangle(box.toFloat(), 4.f);
        }
        g.setColour(palette.text.withAlpha(enabled ? 1.f : .4f));
        g.drawText(text, box, Justification::centred);
    };
    const auto active = roll.translated(roll.getWidth(), 0).withWidth(58);
    g.setColour(palette.insetBackground);
    g.fillRoundedRectangle(roll.getUnion(active).toFloat(), 4.f);
    g.setColour(palette.areaSelection);
    g.fillRoundedRectangle(active.reduced(1).toFloat(), 4.f);
    g.setFont(FontOptions(14.f, Font::bold));
    g.setColour(palette.text);
    g.drawText("Steps", active, Justification::centred);
    const auto title = header.withLeft(active.getRight() + 10).withRight(copy.getX() - 4);
    g.drawText(clip["name"].toString(), title, Justification::centredLeft);
    g.setFont(FontOptions(14.f));
    label(roll, "Piano roll", true);
    label(copy, "Duplicate", true);
    label(unique, "Make Unique", clip.hasProperty("patternId"));
    if (pages > 1) {
        label(previous, String::fromUTF8("‹"), page > 0);
        label(next, String::fromUTF8("›"), page + 1 < pages);
    }
    g.setColour(palette.mutedText);
    g.drawText(pages == 1 ? String("1 bar") : "Bar " + String(page + 1) + " of " + String(pages),
            previous.withX(previous.getRight()).withWidth(94), Justification::centred);
    auto timing = [&](Area rail, const String& name, const String& value, float proportion) {
        g.setColour(palette.text);
        g.drawText(name, rail.withLeft(rail.getX() - 78).withRight(rail.getX() - 10), Justification::centredRight);
        g.drawText(value, rail.withX(rail.getRight() + 10).withWidth(46), Justification::centredLeft);
        auto track = rail.withSizeKeepingCentre(rail.getWidth(), 4);
        g.setColour(palette.border);
        g.fillRect(track);
        track.setWidth(roundToInt(track.getWidth() * proportion));
        g.setColour(palette.copper);
        g.fillRect(track);
        paintFaderThumb(g, { (float) track.getRight(), (float) track.getCentreY() },
                FaderAxis::Horizontal, palette, rail.contains(hover) ? palette.copper : palette.text);
    };
    timing(slider, "Swing", String(swing) + "%", (swing - 50) / 25.f);
    timing(variation, "Humanize", String(humanize) + " ms", humanize / 30.f);
    label(reroll, "Reroll", humanize > 0);

    const auto bar = ruler.withX(0).withWidth(getWidth());
    g.setColour(palette.rulerSurface);
    g.fillRect(bar);
    g.setColour(palette.mutedText);
    g.setFont(FontOptions(12.f));
    g.drawText(clip.getParent().getChildWithName("instrument").isValid() ? "Kit piece" : "Studio kit",
            bar.withTrimmedLeft(12), Justification::centredLeft);
    for (int col = 0; col < Kit::columns; ++col) {
        const auto box = strip(col).getIntersection(ruler);
        const bool current = cursor == page * 16 + col;
        if (current || (available(col) && box.contains(hover))) {
            g.setColour(current ? palette.text : palette.areaSelection);
            g.fillRect(box);
        }
        g.setColour(current ? palette.canvasBackground : col % 4 ? palette.mutedText : palette.text);
        if (available(col)) {
            g.drawText(String(col + 1), box, Justification::centred);
        }
    }
}

void StepEditor::paintLane(Graphics& g, int row) {
    const auto band = lane(row);
    if (!g.clipRegionIntersects(band)) {
        return;
    }
    const auto tone = laneColour(palette, row);
    const Kit kit(clip.getParent());
    const bool muted = kit.silent(row);
    auto title = band.withWidth(grid.getX());
    g.setColour(palette.surface.interpolatedWith(tone, row == selected ? .22f : title.contains(hover) ? .1f : 0.f));
    g.fillRect(title);
    g.setColour(tone);
    g.fillRect(title.removeFromLeft(3));
    paintSymbol(g, row, title.removeFromLeft(34).getCentre().toFloat());
    g.setFont(FontOptions(14.f, Font::bold));
    g.setColour(muted ? palette.mutedText : palette.text);
    g.drawText(Kit::names[row], title.removeFromLeft(75), Justification::centredLeft);
    g.setFont(FontOptions(12.f));
    g.setColour(palette.mutedText);
    g.drawText(MidiMessage::getMidiNoteName(Kit::pitches[row], true, true, 3),
            title.removeFromLeft(28), Justification::centred);
    if (studio && g.clipRegionIntersects(waveform(row))) {
        const auto slot = clip.getParent().getChildWithProperty("kitLane", row);
        const auto audio = slot.isValid() ? AudioAsset::from(slot) : StudioKit::defaults()[row];
        const auto bounds = waveform(row);
        const auto face = bounds.withSizeKeepingCentre(bounds.getWidth(), jmin(32, bounds.getHeight() - 4));
        g.setColour(palette.insetBackground);
        g.fillRoundedRectangle(face.toFloat(), 3.f);
        if (audio) {
            const auto area = face.reduced(3, 1);
            const int frames = slot.getProperty("durationFrames", audio->samples->getNumSamples());
            waveforms.paint(g, audio, area, tone, slot["offsetFrames"], (double) frames / area.getWidth(), 1.f);
        } else {
            g.setColour(palette.destructive);
            g.drawText("Missing", face, Justification::centred);
        }
        if (bounds.contains(hover)) {
            g.setColour(tone);
            g.drawRoundedRectangle(face.toFloat().reduced(.5f), 3.f, 1.f);
        }
    }
    for (bool solo : { false, true }) {
        const auto box = mix(row, solo);
        const auto face = box.withSizeKeepingCentre(22, jmin(22, box.getHeight() - 2));
        const bool on = ((solo ? kit.solo : kit.muted) & (1 << row)) != 0;
        g.setColour(on ? palette.tracks[2] : box.contains(hover) ? palette.areaSelection : palette.insetBackground);
        g.fillRoundedRectangle(face.toFloat(), 3.f);
        g.setColour(on ? palette.inkOn(palette.tracks[2]) : palette.text);
        g.drawText(solo ? "S" : "M", face, Justification::centred);
    }

    const auto ground = palette.canvasBackground.interpolatedWith(tone, selected == row ? .11f : .04f);
    for (int col = 0; col < Kit::columns; ++col) {
        auto box = pad(row, col);
        if (!available(col) || !g.clipRegionIntersects(box)) {
            continue;
        }
        g.setColour(col % 8 < 4 ? ground.interpolatedWith(palette.mutedText, .06f) : ground);
        g.fillRect(box);
        if (col % 4 == 0) {
            g.setColour(palette.border);
            g.fillRect(box.withWidth(1));
        }
        const int value = cells[row][col].velocity;
        const float power = value / 127.f;
        auto face = box.reduced(3, jlimit(2, 5, box.getHeight() / 10))
                .withTrimmedLeft(col % 4 == 0 ? 3 : 0).withTrimmedRight(col % 4 == 3 ? 3 : 0).toFloat();
        auto fill = palette.raisedSurface.interpolatedWith(tone, value ? .3f + power * .7f : .07f);
        if (muted) {
            fill = ground.interpolatedWith(fill, .35f);
        }
        g.setColour(palette.divider);
        g.fillRoundedRectangle(face.translated(0, 1), 4.f);
        g.setGradientFill(ColourGradient(fill.interpolatedWith(Colours::white, value ? .12f : .04f),
                0, face.getY(), fill.interpolatedWith(Colours::black, .08f), 0, face.getBottom(), false));
        g.fillRoundedRectangle(face, 4.f);
        if (value) {
            g.setColour(palette.canvasBackground.withAlpha(.8f));
            g.fillRoundedRectangle(face.getX() + .14f * face.getWidth(), face.getBottom() - 6.f,
                    jmax(1.f, .72f * face.getWidth() * power), 2.5f, 1.f);
        } else {
            Graphics::ScopedSaveState save(g);
            g.setTiledImageFill(texture, 0, 0, .43f);
            g.fillRoundedRectangle(face, 4.f);
            g.setColour(palette.mutedText.withAlpha(.38f));
            g.fillEllipse(face.withSizeKeepingCentre(3.f, 3.f));
        }
        const bool current = cursor == page * 16 + col;
        if (current || box.contains(hover)) {
            g.setColour(current ? palette.text : palette.selectionOutline);
            g.drawRoundedRectangle(face.reduced(.75f), 4.f, current ? 1.6f : 1.f);
        }
    }
    g.setColour(palette.divider);
    g.fillRect(band.withY(band.getBottom() - 1).withHeight(1));
}

void StepEditor::paintVelocity(Graphics& g) {
    const auto tone = laneColour(palette, selected);
    g.setColour(palette.surface);
    g.fillRect(velocity.withX(0).withWidth(getWidth()));
    auto title = velocity.withX(12).withWidth(grid.getX() - 20);
    g.setColour(tone);
    g.setFont(FontOptions(14.f, Font::bold));
    g.drawText(Kit::names[selected], title.translated(0, -9), Justification::centredLeft);
    g.setColour(palette.mutedText);
    g.setFont(FontOptions(13.f));
    const int value = cells[selected][step].velocity;
    g.drawText(value ? "Velocity   " + String(value) : String("Velocity"),
            title.translated(0, 9), Justification::centredLeft);
    g.setFont(FontOptions(11.f));
    g.drawText("127", title.withHeight(16), Justification::centredRight);
    g.drawText("1", title.withY(title.getBottom() - 16).withHeight(16), Justification::centredRight);
    g.setColour(palette.border.withAlpha(.6f));
    g.fillRect(velocity.withSizeKeepingCentre(velocity.getWidth(), 1));
    for (int col = 0; col < Kit::columns; ++col) {
        const auto area = strip(col).getIntersection(velocity);
        if (col % 8 < 4 || area.contains(hover)) {
            g.setColour(palette.mutedText.withAlpha(area.contains(hover) ? .16f : .05f));
            g.fillRect(area);
        }
        if (col % 4 == 0) {
            g.setColour(palette.border);
            g.fillRect(area.withWidth(1));
        }
        const int level = cells[selected][col].velocity;
        if (level) {
            const float height = (velocity.getHeight() - 14) * level / 127.f;
            const float x = area.toFloat().getCentreX();
            const float y = velocity.getBottom() - 7.f - height;
            g.setColour(col == step && (hasKeyboardFocus(false) || drag != Drag::None) ? palette.text : tone);
            g.fillRect(x - 1.f, y, 2.f, height);
            g.fillRoundedRectangle(x - 5.f, y - 1.5f, 10.f, 3.f, 1.f);
        }
    }
}

void StepEditor::paint(Graphics& g) {
    g.fillAll(palette.canvasBackground);
    paintHeader(g);
    for (int row = 0; row < Kit::size; ++row) {
        paintLane(g, row);
    }
    paintVelocity(g);
}

}
