#include "Midi/VectorKey.h"

#include "Array/Buffer.h"
#include "UI/GrainWash.h"

namespace Amaranth {

using namespace juce;

namespace {
struct Finish {
    Colour base, tip;
    float shade, reflection;
};

Finish finishFor(VectorKeyPalette palette, bool black, bool pressed) {
    if (pressed) {
        return { Colour(0xff34aec6), Colour(0xff78e5ef), 0.24f, 0.3f };
    }
    if (palette == VectorKeyPalette::Ivory) {
        return black ? Finish { Colour(0xff413736), Colour(0xff211f20), 0.41f, 0.21f }
                     : Finish { Colour(0xffe4d6c2), Colour(0xfffff4e3), 0.26f, 0.18f };
    }
    if (palette == VectorKeyPalette::SmokedSilver) {
        return black ? Finish { Colour(0xff65666a), Colour(0xffb4b4b6), 0.23f, 0.4f }
                     : Finish { Colour(0xff292a2d), Colour(0xff434448), 0.67f, 0.19f };
    }
    return black ? Finish { Colour(0xffa4afb6), Colour(0xffe5eaef), 0.23f, 0.52f }
                 : Finish { Colour(0xff515f6c), Colour(0xff74818d), 0.54f, 0.19f };
}

// Cache a separable Gaussian wash per key aspect. The tip fades over a fraction of
// the key width so long and short keys retain the same narrow rim.
void fillBloom(Graphics& g, const Path& key, Rectangle<float> face, Image& mask, float opacity) {
    constexpr int width = 48;
    constexpr int maxHeight = 512;
    const int height = jlimit(width, maxHeight, roundToInt(width * face.getHeight() / face.getWidth()));
    if (mask.getHeight() != height) {
        mask = Image(Image::ARGB, width, height, false);
        Image::BitmapData pixels(mask, Image::BitmapData::writeOnly);
        float across[width], along[maxHeight], edge[maxHeight];
        Buffer<float> x(across, width), y(along, height), fade(edge, height);
        x.ramp().sub(0.5f).sqr().mul(-9.8f).exp();
        const float rim = across[0];
        x.sub(rim).div(1.f - rim);
        y.ramp().sub(0.866f).sqr().mul(-10.62f).exp().mul(0.94f).add(0.06f);
        for (const bool tip : { false, true }) {
            fade.ramp(tip ? (height - 1.f) / width : 0.f, (tip ? -1.f : 1.f) / width);
            fade.sqr().mul(tip ? -12.f : -4.6f).exp().subCRev(1.f);
            y.mul(fade);
        }
        for (int row = 0; row < height; ++row) {
            for (int column = 0; column < width; ++column) {
                pixels.setPixelColour(column, row, Colour(0xff05070c).withAlpha(across[column] * along[row]));
            }
        }
    }
    FillType fill(mask, AffineTransform::scale(face.getWidth() / width, face.getHeight() / height)
            .translated(face.getX(), face.getY()));
    fill.setOpacity(opacity);
    g.setFillType(fill);
    g.fillPath(key);
}

void paintReflection(Graphics& g, Rectangle<float> face, float radius, bool silverTip, float opacity) {
    const float width = face.getWidth();
    const float line = jmax(0.6f, width * (silverTip ? 0.095f : 0.072f));
    const float inset = line * 1.25f;
    const float x = face.getX() + inset;
    const float y = face.getBottom() - radius;
    Path reflection;
    reflection.startNewSubPath(x, face.getY() + line);
    reflection.lineTo(x, y);
    if (silverTip) {
        reflection.quadraticTo(x, face.getBottom() - inset, face.getX() + radius, face.getBottom() - inset);
        reflection.lineTo(face.getCentreX(), face.getBottom() - inset);
    }
    g.setColour(Colours::white.withAlpha(opacity));
    g.strokePath(reflection, PathStrokeType(line, PathStrokeType::curved, PathStrokeType::rounded));
}

void paintMarks(Graphics& g, Rectangle<float> face, int note, int middleC,
        bool vertical, bool dark, VectorKeyState state) {
    const bool octave = note % 12 == 0;
    const float width = vertical ? face.getHeight() : face.getWidth();
    const float length = vertical ? face.getWidth() : face.getHeight();
    if (octave) {
        g.setColour((dark && !state.pressed ? Colours::white : Colour(0xff15212a)).withAlpha(0.44f));
        const float size = jmin(10.f, width * 0.55f, length * 0.15f);
        if (size < 6.5f) {
            if (vertical) {
                g.fillRect(face.getRight() - 5.f, face.getCentreY() - 0.5f, 3.f, 1.f);
            } else {
                g.fillRect(face.getCentreX() - 0.5f, face.getBottom() - 5.f, 1.f, 3.f);
            }
        } else {
            g.setFont(FontOptions(size, Font::bold));
            const auto label = vertical ? face.withWidth(size * 2.6f).withRightX(face.getRight())
                                        : face.withHeight(size * 2.f).withBottomY(face.getBottom());
            g.drawText(MidiMessage::getMidiNoteName(note, true, true, middleC), label, Justification::centred, false);
        }
    }
    if (state.reference) {
        const float radius = jmin(3.f, width * 0.17f, length * 0.043f);
        const float position = octave ? (vertical ? 0.64f : 0.74f) : 0.84f;
        const auto centre = vertical ? face.getRelativePoint(position, octave ? 0.61f : 0.5f)
                                     : face.getRelativePoint(0.5f, position);
        const auto dot = Rectangle<float>(radius * 2.f, radius * 2.f).withCentre(centre);
        g.setColour(Colour(0xff83a9c1));
        g.fillEllipse(dot);
        g.setColour(Colour(0xff233c50));
        g.drawEllipse(dot, 0.7f);
    }
}
}

void VectorKeyPainter::paint(Graphics& g, Rectangle<float> area, VectorKeyPalette palette,
        int note, VectorKeyState state, int middleC, bool vertical) const {
    if (!g.clipRegionIntersects(area.getSmallestIntegerContainer()) || area.isEmpty()) {
        return;
    }
    const bool black = MidiMessage::isMidiNoteBlack(note);
    const bool dark = palette != VectorKeyPalette::Ivory;
    const bool silverTip = black && dark;
    const float width = vertical ? area.getHeight() : area.getWidth();
    const float length = vertical ? area.getWidth() : area.getHeight();
    const float seam = jmin(width * 0.25f, jmax(0.6f, width * (black ? 0.1f : 0.065f)));
    const float border = black ? seam : jmin(1.f, width * 0.25f);
    const auto face = Rectangle<float>(width, length).reduced(seam * 0.5f, border * 0.5f);
    const float radius = silverTip ? width * 0.435f : jmin(2.625f, width * 0.18f);
    const auto finish = finishFor(palette, black, state.pressed);
    Path key;
    key.addRoundedRectangle(face.getX(), face.getY(), face.getWidth(), face.getHeight(),
            radius, radius, false, false, true, true);

    {
        Graphics::ScopedSaveState local(g);
        // Reflect across the diagonal so the left highlight becomes the upper one.
        g.addTransform(vertical ? AffineTransform(0.f, 1.f, area.getX(), 1.f, 0.f, area.getY())
                                : AffineTransform::translation(area.getX(), area.getY()));
        ColourGradient fill(finish.base, 0.f, 0.f, finish.tip, 0.f, length, false);
        if (black && !state.pressed && palette == VectorKeyPalette::SmokedSilver) {
            fill.addColour(0.73, Colour(0xff85868a));
        } else {
            fill.addColour(state.pressed ? 0.7 : 0.82, finish.base);
        }
        g.setGradientFill(fill);
        g.fillPath(key);
        fillBloom(g, key, face, black ? accidentalBloom : naturalBloom, finish.shade);
        if (palette == VectorKeyPalette::Silver) {
            if (grain.isNull()) {
                grain = makeGrainWash();
            }
            g.setTiledImageFill(grain, -note * 97, 0, black ? 0.35f : 0.7f);
            g.fillPath(key);
        }
        paintReflection(g, face, radius, silverTip, finish.reflection);
        g.setColour(Colour(0xff090c10));
        g.strokePath(key, PathStrokeType(border));
        if (state.pressed) {
            g.setColour(Colour(0xffecffff));
            const float edge = face.getBottom() - (silverTip ? radius * 0.4f : 1.5f);
            g.drawLine(width * 0.23f, edge, width * 0.77f, edge, 1.25f);
        } else if (state.hovered) {
            Graphics::ScopedSaveState hover(g);
            constexpr float stroke = 1.5f;
            const int back = (int) std::ceil(face.getY() + stroke * 0.5f);
            g.reduceClipRegion(Rectangle<float>(width, length).getSmallestIntegerContainer().withTop(back));
            g.setColour(Colour(dark ? 0xff66dcf6 : 0xff1681af));
            g.strokePath(key, PathStrokeType(stroke));
        }
        if (state.inRange) {
            g.setColour(Colour(0xffffab79));
            g.fillRect(0.f, 0.f, width, 2.5f);
        }
    }
    paintMarks(g, area, note, middleC, vertical, dark, state);
}

}
