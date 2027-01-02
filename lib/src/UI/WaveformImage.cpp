#include "WaveformImage.h"
#include "Algo/WaveformDensity.h"

namespace Amaranth {

std::vector<float> WaveformImage::density(Buffer<float> samples, int width,
        int height, float y, float span) {
    if (samples.empty() || width < 1 || height < 2 || span <= 0.f) {
        return {};
    }
    std::vector<float> levels((size_t) width * height);
    Amaranth::PairedWaveformDensity density(height, y, span);
    const double step = juce::jmax(1., samples.size() - 1.) / width;
    density.addTrace(samples, 0., step, { levels.data(), (int) levels.size() });
    return levels;
}

juce::Image WaveformImage::colour(const std::vector<float>& density,
        int columns, int rows, const DensityColours& colours, bool transparent) {
    if (density.size() != (size_t) columns * rows) {
        return {};
    }
    juce::Image heat(juce::Image::ARGB, columns, rows, false, juce::SoftwareImageType());
    juce::Image::BitmapData pixels(heat, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < rows; ++y) {
        auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
        for (int x = 0; x < columns; ++x) {
            const float value = density[(size_t) x * rows + (size_t) y];
            row[x] = transparent && value <= 0.f ? juce::PixelARGB(0, 0, 0, 0)
                    : colours[(size_t) juce::jlimit(0, 511, juce::roundToInt(value * 511.f))];
        }
    }
    return heat;
}

juce::Image WaveformImage::monochrome(Buffer<float> mono, int width, int height,
        juce::Colour ink, float y, float span) {
    if (width < 1 || height < 2) {
        return {};
    }
    juce::Image image(juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
    if (mono.empty() || (mono.max() == 0.f && mono.min() == 0.f)) {
        return image;
    }
    auto density = WaveformImage::density(mono, width, height, y, span);
    if (density.empty()) {
        return image;
    }
    WaveformDensity::normalize({ density.data(), (int) density.size() });
    juce::Image::BitmapData pixels(image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < height; ++y) {
        auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
        for (int x = 0; x < width; ++x) {
            const float value = density[(size_t) x * (size_t) height + (size_t) y];
            if (value > 0.f) {
                row[x] = ink.withAlpha(0.15f + 0.85f * value).getPixelARGB();
            }
        }
    }
    return image;
}

juce::Image WaveformImage::live(Buffer<float> samples, int width, int height, bool transparent) {
    auto levels = density(samples, width, height);
    for (size_t start = 0; start < levels.size(); start += height) {
        WaveformDensity::normalize({ levels.data() + start, height });
    }
    return colour(levels, width, height, softAlumColours(), transparent);
}

// Only the soft backing is rendered at logical resolution. The foreground keeps
// its device-pixel coverage and original density field.
juce::Image WaveformImage::shadow(const juce::Image& coverage, float scale) {
    constexpr int spread = shadowSpread;
    constexpr int margin = shadowMargin;
    const int traceWidth = juce::jmax(1, juce::roundToInt(coverage.getWidth() / scale));
    const int width = traceWidth + 2 * margin;
    const int height = juce::jmax(1, juce::roundToInt(coverage.getHeight() / scale));
    const auto mask = coverage.rescaled(traceWidth, height).convertedToFormat(juce::Image::SingleChannel);
    juce::Image across(juce::Image::SingleChannel, width, height, true, juce::SoftwareImageType());
    juce::Image stroke(juce::Image::SingleChannel, width, height, true, juce::SoftwareImageType());
    {
        juce::Graphics horizontal(across);
        for (int offset = -spread; offset <= spread; ++offset) {
            horizontal.drawImageAt(mask, margin + offset, 0);
        }
    }
    {
        juce::Graphics vertical(stroke);
        for (int offset = -spread; offset <= spread; ++offset) {
            vertical.drawImageAt(across, 0, offset);
        }
    }
    juce::ImageConvolutionKernel kernel(2 * kernelRadius + 1);
    kernel.createGaussianBlur(blurRadius * 0.5f);
    juce::Image blurred(juce::Image::SingleChannel, width, height, false, juce::SoftwareImageType());
    kernel.applyToImage(blurred, stroke, blurred.getBounds());

    // Cache the black pixels too, so playback repaints only draw a texture.
    juce::Image shadow(juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
    juce::Graphics graphics(shadow);
    graphics.setColour(juce::Colours::black.withAlpha(0.65f));
    graphics.drawImageAt(blurred, 0, 0, true);
    return shadow;
}

}
