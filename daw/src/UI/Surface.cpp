#include "UI/Workspace.h"

namespace Daw {
using namespace juce;

namespace {

// Wrap the outer samples so interpolation crosses the tile boundary.
void wash(Graphics& g, Random& random, int size, int spacing, int strength) {
    const int count = size / spacing;
    Image samples(Image::ARGB, count + 2, count + 2, true);
    for (int y = 1; y <= count; ++y) {
        for (int x = 1; x <= count; ++x) {
            const auto pigment = random.nextBool() ? Colour(0xffa06334) : Colour(0xff384564);
            samples.setPixelAt(x, y, pigment.withAlpha((uint8) random.nextInt(strength)));
        }
        samples.setPixelAt(0, y, samples.getPixelAt(count, y));
        samples.setPixelAt(count + 1, y, samples.getPixelAt(1, y));
    }
    for (int x = 0; x <= count + 1; ++x) {
        samples.setPixelAt(x, 0, samples.getPixelAt(x, count));
        samples.setPixelAt(x, count + 1, samples.getPixelAt(x, 1));
    }
    g.drawImageTransformed(samples, AffineTransform::scale((float) spacing)
            .translated((float) -spacing, (float) -spacing));
}

}

Image Workspace::makeTexture() {
    constexpr int size = 768;
    Random random(0xa17a);
    Image tile(Image::ARGB, size, size, true);
    {
        Graphics g(tile);
        wash(g, random, size, 128, 26);
        wash(g, random, size, 48, 15);
        wash(g, random, size, 12, 9);
        wash(g, random, size, 4, 6);
    }
    Image::BitmapData pixels(tile, Image::BitmapData::readWrite);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const auto grain = random.nextBool() ? Colours::black.withAlpha((uint8) random.nextInt(36))
                                                 : Colours::white.withAlpha((uint8) random.nextInt(6));
            pixels.setPixelColour(x, y, pixels.getPixelColour(x, y).overlaidWith(grain));
        }
    }
    return tile;
}

void Workspace::paintTexture(Graphics& g, Area area, float strength) const {
    Graphics::ScopedSaveState save(g);
    g.setTiledImageFill(texture, 0, 0, strength);
    g.fillRect(area);
}

}
