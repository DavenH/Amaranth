#include "GrainWash.h"

#include "Binary/Gradients.h"

namespace Amaranth {

using namespace juce;

Colour effectPlotAccent(float level) {
    static const Image ramp = PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    return ramp.getPixelAt(roundToInt((ramp.getWidth() - 1) * jmap(jlimit(0.f, 1.f, level), 0.65f, 0.95f)), 0);
}

ColourGradient effectPlotFill(Rectangle<float> area) {
    return ColourGradient(effectPlotAccent(0.72f).withAlpha(0.5f), 0, area.getY(),
            effectPlotAccent(0.25f).withAlpha(0.1f), 0, area.getBottom(), false);
}

// Layer broad, uneven pools and smaller blooms once. Keep the pigment
// fixed in editor coordinates as the response moves over it.
static Image makePigmentWash() {
    Image wash(Image::ARGB, 680, 240, true, SoftwareImageType());
    Graphics brush(wash);
    Random random(0x45ac12);
    for (int radius : { 74, 32, 14, 7 }) {
        const int count = wash.getWidth() * wash.getHeight() / (radius * radius);
        for (int i = 0; i < count; ++i) {
            const float x = random.nextFloat() * wash.getWidth();
            const float y = random.nextFloat() * wash.getHeight();
            const float r = radius * (0.6f + random.nextFloat());
            const auto pigment = random.nextBool() ? Colour(0xffffbd71) : Colour(0xff371613);
            const float strength = radius > 20 ? 0.085f : 0.045f;
            ColourGradient bloom(pigment.withAlpha(strength), x, y,
                    pigment.withAlpha(0.f), x + r, y, true);
            bloom.addColour(0.78, pigment.withAlpha(strength * 0.48f));
            brush.setGradientFill(bloom);
            brush.fillEllipse(x - r, y - r, r * 2, r * 2);
        }
    }
    return wash;
}

void paintPigmentWash(Graphics& g, Rectangle<float> bounds, float opacity) {
    static const Image wash = makePigmentWash();
    Graphics::ScopedSaveState save(g);
    g.setOpacity(opacity);
    const float width = jmax(bounds.getWidth(), (float) wash.getWidth());
    const float height = jmax(bounds.getHeight(), (float) wash.getHeight());
    g.drawImage(wash, bounds.withSize(width, height), RectanglePlacement::stretchToFit);
}

Image makeGrainWash() {
    Image texture(Image::ARGB, 512, 128, true);
    Random random(0x61a3b7);
    {
        Image::BitmapData pixels(texture, Image::BitmapData::writeOnly);
        for (int y = 0; y < texture.getHeight(); ++y) {
            for (int x = 0; x < texture.getWidth(); ++x) {
                const auto tone = random.nextBool() ? Colours::white : Colours::black;
                pixels.setPixelColour(x, y, tone.withAlpha((juce::uint8) random.nextInt(12)));
            }
        }
    }
    Graphics graphics(texture);
    for (int wash = 0; wash < 8; ++wash) {
        const float x = wash * 67.f - 20.f;
        const float y = random.nextFloat() * 100.f;
        const auto tone = wash % 3 == 0 ? Colour(0xffe5d4b8) : Colour(0xff9ab8d6);
        graphics.setGradientFill(ColourGradient(tone.withAlpha(0.085f), x, y,
                tone.withAlpha(0.f), x + 70.f, y + 40.f, true));
        graphics.fillEllipse(x - 70.f, y - 50.f, 140.f, 100.f);
    }
    return texture;
}

}
