#include "UI/ReferenceWaveformPreview.h"

#include <Algo/WaveformDensity.h>
#include <Algo/PeakCounter.h>
#include <Audio/PitchedSample.h>
#include <Array/ScopedAlloc.h>
#include <algorithm>
#include <array>

#include "UI/CanvasChromePalette.h"

namespace CycleV2 {

namespace {

constexpr int kHeatRows = 384;

float normalizeWaveform(Buffer<float> samples) {
    const float peak = samples.empty() ? 0.f : juce::jmax(samples.max(), -samples.min());
    if (peak > 0.f) {
        samples.mul(1.f / peak);
    }
    return peak;
}

std::vector<float> pairedHeatDensity(Buffer<float> samples, int width = waveformHeatColumns,
        int height = kHeatRows, float y = 0.f, float span = 1.f) {
    if (samples.empty() || width < 1 || height < 2 || span <= 0.f) {
        return {};
    }
    std::vector<float> levels((size_t) width * height);
    Amaranth::PairedWaveformDensity density(height, y, span);
    const double step = juce::jmax(1., samples.size() - 1.) / width;
    density.addTrace(samples, 0., step, { levels.data(), (int) levels.size() });
    return levels;
}

void normalizeDensity(std::vector<float>& density) {
    Buffer<float> values(density.data(), (int) density.size());
    Amaranth::WaveformDensity::normalize(values);
}

std::array<juce::PixelARGB, 512> softAlumColours() {
    // The separate coverage mask owns alpha. Its edge can sample zero density.
    juce::ColourGradient gradient(juce::Colour(0xff303030), 0.f, 0.f, juce::Colour(0xfff3f1e8), 1.f, 0.f, false);
    gradient.addColour(0.251, juce::Colour(0xff152c66));
    gradient.addColour(0.422, juce::Colour(0xff37265a));
    gradient.addColour(0.638, juce::Colour(0xff852e53));
    gradient.addColour(0.809, juce::Colour(0xffbd474d));
    gradient.addColour(0.904, juce::Colour(0xffad713d));
    gradient.addColour(0.971, juce::Colour(0xffd0ac7f));
    std::array<juce::PixelARGB, 512> colours;
    gradient.createLookupTable(colours.data(), (int) colours.size());
    return colours;
}

std::array<juce::PixelARGB, 512> signalHeatColours(WaveformColourStyles::Style style) {
    const auto gradient = WaveformColourStyles::gradient(style);
    std::array<juce::PixelARGB, 512> result;
    for (int index = 0; index < (int) result.size(); ++index) {
        result[(size_t) index] = gradient.getPixelAt(index, 0).withAlpha(1.f).getPixelARGB();
    }
    return result;
}

juce::Image colourDensity(const std::vector<float>& density,
        const std::array<juce::PixelARGB, 512>& colours) {
    constexpr int columns = waveformHeatColumns;
    constexpr int rows = kHeatRows;
    if (density.size() != (size_t) columns * rows) {
        return {};
    }
    juce::Image heat(juce::Image::ARGB, columns, rows, false, juce::SoftwareImageType());
    juce::Image::BitmapData pixels(heat, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < rows; ++y) {
        auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
        for (int x = 0; x < columns; ++x) {
            const float value = density[(size_t) x * rows + (size_t) y];
            row[x] = colours[(size_t) juce::jlimit(0, 511, juce::roundToInt(value * 511.f))];
        }
    }
    return heat;
}

struct HeatPosition {
    int index {};
    unsigned int fraction {};
};

HeatPosition heatPosition(float unit, int size) {
    const float position = juce::jlimit(0.f, (float) (size - 1), unit * (size - 1));
    const int index = juce::jmin(size - 2, (int) position);
    return { index, (unsigned int) juce::roundToInt((position - index) * 256.f) };
}

void paintWaveformHeat(juce::Image& image, const juce::Image& heat, const ZoomRect& viewport, bool filled) {
    const int width = image.getWidth();
    const int height = image.getHeight();
    juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readWrite);
    if (filled) {
        const auto neutral = CanvasChromePalette::text.getPixelARGB();
        for (int y = 0; y < height; ++y) {
            auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
            for (int x = 0; x < width; ++x) {
                const int alpha = row[x].getAlpha();
                const int fill = alpha - row[x].getRed();
                auto colour = neutral;
                colour.multiplyAlpha(alpha);
                colour.setARGB((juce::uint8) juce::jmin(255,
                                alpha + WaveformColourStyles::fillGridBacking * fill),
                        colour.getRed(), colour.getGreen(), colour.getBlue());
                row[x] = colour;
            }
        }
        return;
    }
    std::vector<HeatPosition> columns((size_t) width);
    for (int x = 0; x < width; ++x) {
        columns[(size_t) x] = heatPosition(viewport.x + viewport.w * x / juce::jmax(1, width - 1),
                heat.getWidth());
    }
    std::vector<juce::PixelARGB> heatRow((size_t) heat.getWidth());
    const auto* columnLookup = columns.data();
    auto* blendedRow = heatRow.data();
    juce::Image::BitmapData colours(heat, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < height; ++y) {
        const auto position = heatPosition(viewport.y + viewport.h * y / (height - 1), heat.getHeight());
        const auto* upper = reinterpret_cast<const juce::PixelARGB*>(colours.getLinePointer(position.index));
        const auto* lower = reinterpret_cast<const juce::PixelARGB*>(colours.getLinePointer(position.index + 1));
        for (int x = 0; x < heat.getWidth(); ++x) {
            blendedRow[x] = upper[x];
            blendedRow[x].tween(lower[x], position.fraction);
        }
        auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
        for (int x = 0; x < width; ++x) {
            const int alpha = row[x].getAlpha();
            if (alpha > 0) {
                const auto column = columnLookup[x];
                auto colour = blendedRow[column.index];
                colour.tween(blendedRow[column.index + 1], column.fraction);
                if (alpha < 255) {
                    colour.multiplyAlpha(alpha);
                }
                row[x] = colour;
            }
        }
    }
}

}

ReferenceWaveformResolution referenceWaveformResolution(const std::vector<int>& crossings,
        int start, int end, int pixelWidth, float physicalScale) {
    const auto first = std::lower_bound(crossings.begin(), crossings.end(), start);
    const auto last = std::lower_bound(first, crossings.end(), end);
    const auto count = (size_t) std::distance(first, last);
    const bool useLine = pixelWidth > 0 && count <= (size_t) pixelWidth;
    const bool useFill = useLine && physicalScale > 0.f
            && count <= (size_t) ((float) pixelWidth / (2.f * physicalScale));
    return { count, useLine, useFill };
}

juce::AudioBuffer<float> referenceWaveformPreview(const StereoBuffer& audio) {
    juce::AudioBuffer<float> result(1, audio.left.size());
    if (audio.left.empty()) {
        return result;
    }
    Buffer<float> mono(result, 0);
    audio.left.copyTo(mono);
    if (audio.numChannels > 1) {
        mono.add(audio.right);
    }
    normalizeWaveform(mono);
    return result;
}

std::vector<float> referenceWaveformDensity(Buffer<float> mono, int width, int height,
        float y, float span) {
    if (mono.empty() || width < 1 || height < 2 || span <= 0.f) {
        return {};
    }
    Amaranth::WaveformDensity column(height, y, span);
    std::vector<float> density((size_t) width * (size_t) height);
    const float sampleStep = (float) (mono.size() - 1) / (float) width;
    for (int x = 0; x < width; ++x) {
        const float start = (float) x * sampleStep;
        const float end = juce::jmin((float) (mono.size() - 1), (float) (x + 1) * sampleStep);
        column.clear();
        column.addTrace(mono, start, end);
        column.counts().copyTo(Buffer<float>(density.data() + (size_t) x * height, height));
    }
    return density;
}

juce::Image referenceWaveformHeatmap(const StereoBuffer& audio, int width, int height) {
    auto preview = referenceWaveformPreview(audio);
    return referenceWaveformHeatmap(Buffer<float>(preview, 0), width, height);
}

juce::Image referenceWaveformHeatmap(Buffer<float> mono, int width, int height,
        float y, float span) {
    if (width < 1 || height < 2) {
        return {};
    }
    juce::Image image(juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
    if (mono.empty() || (mono.max() == 0.f && mono.min() == 0.f)) {
        return image;
    }
    auto density = pairedHeatDensity(mono, width, height, y, span);
    if (density.empty()) {
        return image;
    }
    normalizeDensity(density);
    juce::Image::BitmapData pixels(image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < height; ++y) {
        auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
        for (int x = 0; x < width; ++x) {
            const float value = density[(size_t) x * (size_t) height + (size_t) y];
            if (value > 0.f) {
                row[x] = CanvasChromePalette::text.withAlpha(0.15f + 0.85f * value).getPixelARGB();
            }
        }
    }
    return image;
}

WaveformPreviewSource::WaveformPreviewSource(Buffer<float> samples, WaveformPalette colours) :
        mono(1, samples.size())
    ,   palette(colours) {
    Buffer<float> normalized(mono, 0);
    samples.copyTo(normalized);
    silent = normalized.empty() || (normalized.max() == 0.f && normalized.min() == 0.f);
    zeroCrossings = PeakCounter::findZeroCrossings(normalized, 0);
}

WaveformPreviewSource::WaveformPreviewSource(const StereoBuffer& audio) :
        mono(referenceWaveformPreview(audio))
    ,   palette(WaveformPalette::Monochrome) {
    Buffer<float> samples(mono, 0);
    silent = samples.empty() || (samples.max() == 0.f && samples.min() == 0.f);
    zeroCrossings = PeakCounter::findZeroCrossings(samples, 0);
}

const juce::Image& WaveformPreviewSource::coloursFor(WaveformColourStyles::Style style) const {
    if (heatField.isValid() && (palette == WaveformPalette::LiveDensity || heatStyle == style)) {
        return heatField;
    }
    Buffer<float> samples(const_cast<float*>(mono.getReadPointer(0)), mono.getNumSamples());
    if (palette == WaveformPalette::LiveDensity) {
        // Match live waveforms by mapping each time slice's peak to the brightest stop.
        auto levels = pairedHeatDensity(samples);
        for (size_t start = 0; start < levels.size(); start += kHeatRows) {
            Amaranth::WaveformDensity::normalize({ levels.data() + start, kHeatRows });
        }
        static const auto colours = softAlumColours();
        heatField = colourDensity(levels, colours);
        ++heatBuilds;
    } else {
        if (density.empty()) {
            density = signalWaveformHeatDensity(samples);
            ++heatBuilds;
        }
        heatField = signalWaveformHeatField(density, style);
        heatStyle = style;
    }
    ++colourBuilds;
    return heatField;
}

juce::Image signalWaveformHeatmap(const std::vector<float>& mono, int width, int height) {
    const WaveformPreviewSource source(Buffer<float>(const_cast<float*>(mono.data()), (int) mono.size()));
    return signalWaveformHeatmap(source, width, height);
}

juce::Image signalWaveformHeatmap(const WaveformPreviewSource& source, int width, int height,
        WaveformColourStyles::Style style) {
    const auto geometry = signalWaveformCoverage(source, width, height);
    return source.silent || !geometry.isValid() ? geometry
            : recolourSignalWaveform(geometry, source.coloursFor(style), ZoomRect());
}

juce::Image signalWaveformCoverage(const WaveformPreviewSource& source, int width, int height) {
    Buffer<float> samples(const_cast<float*>(source.mono.getReadPointer(0)), source.mono.getNumSamples());
    if (source.silent) {
        return referenceWaveformHeatmap(samples, width, height);
    }
    const auto resolution = referenceWaveformResolution(source.zeroCrossings, 0, samples.size(), width);
    ++source.geometryBuilds;
    return signalWaveformCoverage(samples, width, height, ZoomRect(), resolution.useLine);
}

std::vector<float> signalWaveformHeatDensity(Buffer<float> mono) {
    auto density = pairedHeatDensity(mono);
    if (!density.empty()) {
        normalizeDensity(density);
    }
    return density;
}

juce::Image signalWaveformHeatField(Buffer<float> mono, WaveformColourStyles::Style style) {
    return signalWaveformHeatField(signalWaveformHeatDensity(mono), style);
}

juce::Image signalWaveformHeatField(const std::vector<float>& density, WaveformColourStyles::Style style) {
    return colourDensity(density, signalHeatColours(style));
}

void paintWaveformImage(juce::Graphics& graphics, const juce::Image& image,
        const ZoomRect& imageViewport, const ZoomRect& viewport, juce::Rectangle<float> bounds) {
    if (!image.isValid() || viewport.w <= 0.f || viewport.h <= 0.f) {
        return;
    }
    const juce::Rectangle<float> imageBounds {
            bounds.getX() + (imageViewport.x - viewport.x) / viewport.w * bounds.getWidth(),
            bounds.getY() + (imageViewport.y - viewport.y) / viewport.h * bounds.getHeight(),
            imageViewport.w / viewport.w * bounds.getWidth(),
            imageViewport.h / viewport.h * bounds.getHeight() };
    juce::Graphics::ScopedSaveState saved(graphics);
    graphics.reduceClipRegion(bounds.toNearestInt());
    graphics.drawImage(image, imageBounds, juce::RectanglePlacement::stretchToFit);
}

juce::Image recolourSignalWaveform(const juce::Image& geometry, const juce::Image& heatField,
        const ZoomRect& viewport, bool filled) {
    auto image = geometry.createCopy();
    paintWaveformHeat(image, heatField, viewport, filled);
    return image;
}

juce::Image renderSignalWaveform(Buffer<float> mono, int width, int height,
        const ZoomRect& viewport, const juce::Image& heatField, bool useLine,
        juce::Range<float> sampleRange) {
    if (!heatField.isValid()) {
        return {};
    }
    auto image = signalWaveformCoverage(mono, width, height, viewport, useLine, sampleRange);
    if (image.isValid()) {
        paintWaveformHeat(image, heatField, viewport, false);
    }
    return image;
}

juce::Image signalWaveformCoverage(Buffer<float> mono, int width, int height,
        const ZoomRect& viewport, bool useLine, juce::Range<float> sampleRange, ReferenceWaveformLineStyle style) {
    if (width < 1 || height < 2 || viewport.h <= 0.f) {
        return {};
    }
    if (useLine) {
        return referenceWaveformLine(mono, width, height, viewport.y, viewport.h, sampleRange, style);
    }
    juce::Image image(juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
    if (!mono.empty() && (mono.max() != 0.f || mono.min() != 0.f)) {
        const auto density = referenceWaveformDensity(mono, width, height, viewport.y, viewport.h);
        juce::Image::BitmapData pixels(image, juce::Image::BitmapData::writeOnly);
        const auto white = juce::Colours::white.getPixelARGB();
        for (int y = 0; y < height; ++y) {
            auto* row = reinterpret_cast<juce::PixelARGB*>(pixels.getLinePointer(y));
            for (int x = 0; x < width; ++x) {
                if (density[(size_t) x * (size_t) height + (size_t) y] > 0.f) {
                    row[x] = white;
                }
            }
        }
    }
    return image;
}

juce::Image referenceWaveformLine(Buffer<float> mono, int width, int height,
        float y, float span, juce::Range<float> sampleRange, ReferenceWaveformLineStyle style) {
    if (mono.empty() || width < 1 || height < 2 || span <= 0.f) {
        return {};
    }
    juce::Image image(juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
    ScopedAlloc<float> memory(mono.size() * 2);
    auto horizontal = memory.place(mono.size());
    auto vertical = memory.place(mono.size());
    if (sampleRange.isEmpty()) {
        sampleRange = { 0.f, (float) juce::jmax(1, mono.size() - 1) };
    }
    const float xScale = (float) (width - 1) / sampleRange.getLength();
    horizontal.ramp(-sampleRange.getStart() * xScale, xScale);
    mono.copyTo(vertical);
    vertical.mul(-0.5f).add(0.5f - y).mul((float) (height - 1) / span);
    juce::Path trace;
    trace.preallocateSpace(mono.size() * 3);
    trace.startNewSubPath(horizontal[0], vertical[0]);
    for (int index = 1; index < mono.size(); ++index) {
        trace.lineTo(horizontal[index], vertical[index]);
    }
    if (sampleRange.getEnd() > (float) (mono.size() - 1)) {
        trace.lineTo((float) (width - 1), vertical.back());
    }
    juce::Graphics graphics(image);
    if (style.fillAlpha > 0.f) {
        const float baseline = (0.5f - y) * (float) (height - 1) / span;
        auto area = trace;
        area.lineTo(trace.getCurrentPosition().x, baseline);
        area.lineTo(horizontal[0], baseline);
        area.closeSubPath();
        graphics.setColour((style.encodeFill ? juce::Colours::black : CanvasChromePalette::text)
                .withAlpha(style.fillAlpha));
        graphics.fillPath(area);
    }
    graphics.setColour(style.encodeFill ? juce::Colours::white : CanvasChromePalette::text);
    graphics.strokePath(trace, juce::PathStrokeType(style.strokeWidth));
    return image;
}

juce::Image loadReferenceWaveformHeatmap(const juce::File& file) {
    PitchedSample sample;
    if (sample.load(file.getFullPathName(), 5.0) < 0) {
        return {};
    }
    return referenceWaveformHeatmap(sample.audio, 512, 96);
}

}
