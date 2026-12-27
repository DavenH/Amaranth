#include "GrainWash.h"

namespace Amaranth {

using namespace juce;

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
