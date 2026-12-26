#include <stdexcept>

#include "UI/SpectrumHistory.h"

#include "Binary/Gradients.h"
#include "UI/ColorGradient.h"

namespace Amaranth {

using namespace juce;

static const auto& burntAlum() {
    static const auto pixels = [] {
        const auto image = PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
        std::array<PixelARGB, 512> lut;
        jassert(image.getWidth() == (int) lut.size());
        for (int i = 0; i < (int) lut.size(); ++i) {
            const float alpha = ColorGradient::squash((float) i / lut.size());
            lut[i] = image.getPixelAt(i, 0).withAlpha(alpha).getPixelARGB();
        }
        return lut;
    }();
    return pixels;
}

SpectrumHistory::SpectrumHistory(const StreamingStft& stream, double rate, Settings config) :
        settings     (config)
    ,   hop          (stream.hopSize())
    ,   centreOffset ((stream.windowSize() - hop) / 2) {
    if (config.rows < 1 || config.columns < 1 || !(config.rangeDb > 0.f)
            || !(config.lowHz > 0.f && config.lowHz < config.highHz && config.lowHz < rate / 2.)) {
        throw std::invalid_argument("Invalid spectrum dimensions or frequency range");
    }
    levels.ensureSize(config.rows);
    history.resize((size_t) config.rows * config.columns);
    peak.resize(config.rows);
    const int bins = stream.windowSize() / 2 - 1;
    const double high = jmin<double>(config.highHz, rate / 2.);
    auto bin = [&](int y) {
        const double hz = config.lowHz * std::pow(high / config.lowHz, (double) y / config.rows);
        return jlimit(0, bins, roundToInt(hz * stream.windowSize() / rate) - 1);
    };
    for (int y = config.rows; y > 0; --y) {
        const int start = jmin(bins - 1, bin(y - 1));
        bands.emplace_back(start, jmax(start + 1, bin(y)));
    }
}

void SpectrumHistory::append(int64 end, Buffer<float> power, bool reset) {
    // Each column spans one hop centred on the Hann window.
    end -= centreOffset;
    if (reset || endSample + hop != end) {
        rebuild = true;
        count = 0;
        pending = 0;
        expired = 0;
        head = 0;
    }
    for (int y = 0; y < settings.rows; ++y) {
        const auto band = bands[y];
        levels[y] = power.section(band.getStart(), band.getLength()).max();
    }
    levels.threshLT(1.e-20f).ln().mul(5110.f / (settings.rangeDb * 2.302585093f)).add(511.f);
    auto* column = history.data() + head * settings.rows;
    for (int y = 0; y < settings.rows; ++y) {
        column[y] = (uint16) (std::isfinite(levels[y]) ? jlimit(0.f, 511.f, levels[y]) : 0.f);
    }
    endSample = end;
    head = (head + 1) % settings.columns;
    expired += count == settings.columns;
    count = jmin(count + 1, settings.columns);
    ++pending;
}

int SpectrumHistory::xAt(int64 sample) const {
    return (int) std::floor((sample - origin) / scale);
}

RectangleList<int> SpectrumHistory::update(double firstSample, double samplesPerPixel, int width) {
    RectangleList<int> dirty;
    if (width <= 0 || samplesPerPixel <= 0.) {
        return dirty;
    }
    if (width != raster.getWidth()) {
        raster = Image(Image::ARGB, width, settings.rows, true, SoftwareImageType());
        rebuild = true;
    }
    if (rebuild || origin != firstSample || scale != samplesPerPixel) {
        origin = firstSample;
        scale = samplesPerPixel;
        dirty.add(raster.getBounds());
    } else if (pending > 0) {
        auto invalidate = [&](int64 end, int length) {
            const int left = xAt(end - (int64) length * hop);
            dirty.add(raster.getBounds().getIntersection({ left, 0, xAt(end) - left + 1, settings.rows }));
        };
        invalidate(endSample, pending);
        if (expired > 0) {
            invalidate(endSample - (int64) count * hop, expired);
        }
    }
    for (auto area : dirty) {
        render(area);
    }
    rebuild = false;
    pending = 0;
    expired = 0;
    return dirty;
}

void SpectrumHistory::render(Rectangle<int> area) {
    const auto& palette = burntAlum();
    Image::BitmapData pixels(raster, Image::BitmapData::writeOnly);
    const auto start = endSample - (int64) count * hop;
    const int base = head + settings.columns - count;
    for (int x = area.getX(); x < area.getRight(); ++x) {
        const double offset = origin + x * scale - start;
        const int first = jmax(0, (int) std::floor(offset / hop));
        const int last = jmin(count, (int) std::ceil((offset + scale) / hop));
        std::fill(peak.begin(), peak.end(), 0);
        for (int i = first; i < last; ++i) {
            const auto* column = history.data() + ((base + i) % settings.columns) * settings.rows;
            for (int y = 0; y < settings.rows; ++y) {
                peak[y] = jmax(peak[y], column[y]);
            }
        }
        for (int y = 0; y < settings.rows; ++y) {
            *reinterpret_cast<PixelARGB*>(pixels.getPixelPointer(x, y)) = palette[peak[y]];
        }
    }
}

}
