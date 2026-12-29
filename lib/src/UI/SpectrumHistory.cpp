#include <initializer_list>
#include <stdexcept>

#include "UI/SpectrumHistory.h"

#include "Binary/Gradients.h"
#include "UI/ColorGradient.h"

namespace Amaranth {

using namespace juce;

struct SignalPalette {
    DensityColours current;
    DensityColours stale;

    explicit SignalPalette(const DensityColours& colours) : current(colours) {
        current.front() = Colours::transparentBlack.getPixelARGB();
        stale = current;
        for (auto& pixel : stale) {
            pixel.multiplyAlpha(0.4f);
        }
    }
};

static DensityColours gradientColours(Colour low, Colour high,
        std::initializer_list<std::pair<double, Colour>> stops) {
    ColourGradient gradient(low, 0.f, 0.f, high, 1.f, 0.f, false);
    for (auto [position, colour] : stops) {
        gradient.addColour(position, colour);
    }
    DensityColours result;
    gradient.createLookupTable(result.data(), (int) result.size());
    return result;
}

const DensityColours& softAlumColours() {
    static const auto colours = gradientColours(Colour(0xff303030), Colour(0xfff3f1e8), {
        { 0.251, Colour(0xff152c66) }, { 0.422, Colour(0xff37265a) },
        { 0.638, Colour(0xff852e53) }, { 0.809, Colour(0xffbd474d) },
        { 0.904, Colour(0xffad713d) }, { 0.971, Colour(0xffd0ac7f) }
    });
    return colours;
}

static const Image& burntAlum() {
    static const auto image = PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    return image;
}

static SignalPalette burntAlumWaveform() {
    const auto& image = burntAlum();
    DensityColours lut {};
    for (int i = 1; i < (int) lut.size(); ++i) {
        const float level = (float) i / (lut.size() - 1);
        // Expand the upper log densities across Burnt Alum's rust and gold, below the white tip.
        const float position = 0.35f + 0.55f * square(square(level));
        auto colour = image.getPixelAt(roundToInt(position * (image.getWidth() - 1)), 0);
        // Lift sparse crossings toward red for the offline preview.
        colour = colour.interpolatedWith(Colour(0xffff7441), jmax(0.f, 0.39f - colour.getPerceivedBrightness()));
        lut[i] = colour.withMultipliedBrightness(1.12f).getPixelARGB();
    }
    return SignalPalette(lut);
}

static const SignalPalette& waveformPalette(bool light, WaveformRamp ramp) {
    if (!light) {
        if (ramp == WaveformRamp::BurntAlum) {
            static const auto burnt = burntAlumWaveform();
            return burnt;
        }
        static const SignalPalette soft(softAlumColours());
        return soft;
    }
    // Reserve the deepest reds for the small differences near the log-density peak.
    static const SignalPalette pale(gradientColours(Colour(0xffe5b08b), Colour(0xff31182e), {
        { 0.29, Colour(0xffcf825c) }, { 0.59, Colour(0xffe4a257) },
        { 0.78, Colour(0xffd26a39) }, { 0.89, Colour(0xffc63326) },
        { 0.955, Colour(0xff8c1c2e) }, { 0.99, Colour(0xff551e34) }
    }));
    return pale;
}

static const SignalPalette& spectrumPalette(bool light) {
    if (light) {
        static const SignalPalette ironOxide(gradientColours(Colour(0x00d5a980), Colour(0xff18273a), {
            { 0.24, Colour(0xafce9757) }, { 0.45, Colour(0xdad27241) },
            { 0.62, Colour(0xffae4739) }, { 0.78, Colour(0xff684050) }, { 0.92, Colour(0xff3b354e) }
        }));
        return ironOxide;
    }
    static const auto dark = [] {
        const auto& image = burntAlum();
        DensityColours lut;
        jassert(image.getWidth() == (int) lut.size());
        for (int i = 0; i < (int) lut.size(); ++i) {
            const float alpha = ColorGradient::squash((float) i / lut.size());
            lut[i] = image.getPixelAt(i, 0).withAlpha(alpha).getPixelARGB();
        }
        return SignalPalette(lut);
    }();
    return dark;
}

SignalHistory::SignalHistory(const StreamingStft& stream, int height, int columns, Plot type,
        WaveformRamp ramp) :
        plot         (type)
    ,   waveformRamp (ramp)
    ,   rows         (height)
    ,   capacity     (columns)
    ,   hop          (stream.hopSize())
    ,   centreOffset ((stream.windowSize() - hop) / 2) {
    if (rows < 1 || columns < 1) {
        throw std::invalid_argument("Invalid signal history dimensions");
    }
    peak.resize(rows);
}

SpectrumHistory::SpectrumHistory(const StreamingStft& stream, double rate, Settings config) :
        SignalHistory(stream, config.rows, config.columns, Plot::Spectrum)
    ,   settings(config) {
    if (!(config.rangeDb > 0.f)
            || !(config.lowHz > 0.f && config.lowHz < config.highHz && config.lowHz < rate / 2.)) {
        throw std::invalid_argument("Invalid spectrum dimensions or frequency range");
    }
    levels.ensureSize(config.rows);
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

void SignalHistory::trimOverlap(int64 start, int64 end) {
    auto it = timeline.lower_bound(start);
    if (it != timeline.begin()) {
        auto left = std::prev(it)->second;
        // A partial replay can lie entirely inside a previously heard hop.
        if (left->end > end) {
            auto right = written.insert(std::next(left), *left);
            right->start = end;
            timeline.emplace(end, right);
        }
        left->end = jmin(left->end, start);
    }
    // Every existing interval is at most one hop long. Only the two edges can survive.
    while (it != timeline.end() && it->first < end) {
        auto column = it->second;
        if (column->end > end) {
            auto node = timeline.extract(it);
            column->start = end;
            node.key() = end;
            timeline.insert(std::move(node));
            break;
        }
        written.erase(column);
        it = timeline.erase(it);
    }
}

void SignalHistory::setCurrentRevision(uint64 revision, uint64 firstPass) {
    if (revision != currentRevision || firstPass != firstCurrentPass) {
        currentRevision = revision;
        firstCurrentPass = firstPass;
        dirty.clear();
        dirty.add(raster.getBounds());
    }
}

SignalHistory::Column& SignalHistory::append(int64 end, uint64 revision, uint64 pass) {
    end -= centreOffset;
    const int64 start = end - hop;
    if (!pass) {
        pending.clear();
    } else if ((int) pending.size() == capacity) {
        pending.pop_front();
    }
    // Untimed writes belong to the current run and are published immediately.
    pending.push_back({ start, end, revision, pass ? pass : firstCurrentPass, std::vector<uint16>(rows), start, {} });
    if (pass == 0) {
        commit(end);
        return written.back();
    }
    return pending.back();
}

void SignalHistory::commit(int64 end) {
    const int64 start = pending.front().start;
    trimOverlap(start, end);
    while ((int) written.size() >= capacity) {
        const auto& oldest = written.front();
        invalidate(oldest.start, oldest.end);
        timeline.erase(oldest.start);
        written.pop_front();
    }
    written.splice(written.end(), pending, pending.begin());
    written.back().end = end;
    timeline.emplace(start, std::prev(written.end()));
    invalidate(start, end);
}

void SignalHistory::present(uint64 firstPass, uint64 pass, int64 sample) {
    // Only the most recently published hop can be partially audible.
    if (!written.empty()) {
        auto& last = written.back();
        if (last.pass && last.pass >= firstPass && last.pass <= pass) {
            const int64 end = last.sourceStart + hop;
            const int64 limit = last.pass == pass ? jmin(end, sample) : end;
            if (limit > last.end) {
                trimOverlap(last.end, limit);
                invalidate(last.end, limit);
                last.end = limit;
            }
        }
    }
    while (!pending.empty()) {
        const auto& next = pending.front();
        if (next.pass < firstPass) {
            pending.pop_front();
        } else if (next.pass > pass || (next.pass == pass && sample <= next.start)) {
            break;
        } else {
            commit(next.pass == pass ? jmin(next.end, sample) : next.end);
        }
    }
}

WaveformHistory::WaveformHistory(const StreamingStft& stream, int height, int columns,
        WaveformRamp ramp) :
        SignalHistory(stream, height, columns, Plot::Waveform, ramp)
    ,   coverage(height)
    ,   density(height)
    ,   heat(height) {
    if (height > 256) {
        throw std::invalid_argument("Waveform traces require at most 256 rows");
    }
}

void WaveformHistory::write(int64 end, StreamingStft& stream) {
    auto& column = append(end, stream.revision(), stream.pass());
    coverage.clear();
    heat.zero();
    const auto start = (stream.windowSize() - stream.hopSize()) / 2;
    for (int ch = 0; ch < 2; ++ch) {
        auto samples = stream.centreHop(ch);
        if (samples.max() != 0.f || samples.min() != 0.f) {
            coverage.addTrace(samples, 0.f, (float) samples.size() - 1.f);
            density.addTrace(stream.windowSamples(ch), start, stream.hopSize(), heat);
            // Identical channels contribute twice to the heat but share one outline.
            if (ch == 1 && std::equal(samples.begin(), samples.end(), stream.centreHop(0).begin())) {
                continue;
            }
            column.traces.reserve(column.traces.size() + samples.size());
            for (float sample : samples) {
                column.traces.push_back((uint8) coverage.sampleRow(sample));
            }
        }
    }
    // Borrowed context supplies colour only. Never paint a neighbouring hop's peaks.
    auto mask = coverage.counts();
    for (int y = 0; y < heat.size(); ++y) {
        if (mask[y] == 0.f) {
            heat[y] = 0.f;
        }
    }
    WaveformDensity::normalize(heat);
    heat.mul(511.f);
    for (int y = 0; y < heat.size(); ++y) {
        column.levels[y] = (uint16) jlimit(0, 511, roundToInt(heat[y]));
    }
}

void SpectrumHistory::write(int64 end, Buffer<float> power, uint64 revision, uint64 pass) {
    auto& column = append(end, revision, pass).levels;
    for (int y = 0; y < settings.rows; ++y) {
        const auto band = bands[y];
        levels[y] = power.section(band.getStart(), band.getLength()).max();
    }
    levels.threshLT(1.e-20f).ln().mul(5110.f / (settings.rangeDb * 2.302585093f)).add(511.f);
    for (int y = 0; y < settings.rows; ++y) {
        column[y] = (uint16) (std::isfinite(levels[y]) ? jlimit(0.f, 511.f, levels[y]) : 0.f);
    }
}

void SignalHistory::invalidate(int64 start, int64 end) {
    if (raster.isNull()) {
        return;
    }
    // The waveform heat interpolates between hop centres when zoomed in.
    if (plot == Plot::Waveform && scale < hop) {
        start -= hop / 2;
        end += hop / 2;
    }
    const double left = jlimit(0., (double) raster.getWidth(), (start - origin) / scale);
    const double right = jlimit(0., (double) raster.getWidth(), (end - origin) / scale);
    const int x = (int) std::floor(left);
    dirty.add({ x, 0, (int) std::ceil(right) - x, rows });
}

void SignalHistory::setLightBackground(bool light) {
    if (lightBackground != light) {
        lightBackground = light;
        releaseImage();
    }
}

void SignalHistory::releaseImage() {
    raster = {};
    dirty.clear();
}

RectangleList<int> SignalHistory::update(double firstSample, double samplesPerPixel, int width) {
    RectangleList<int> changes;
    if (width <= 0 || samplesPerPixel <= 0.) {
        return changes;
    }
    if (width != raster.getWidth() || origin != firstSample || scale != samplesPerPixel) {
        if (width != raster.getWidth()) {
            raster = Image(Image::ARGB, width, rows, true, SoftwareImageType());
        }
        origin = firstSample;
        scale = samplesPerPixel;
        dirty.clear();
        changes.add(raster.getBounds());
    } else {
        changes.swapWith(dirty);
    }
    for (auto area : changes) {
        render(area);
    }
    return changes;
}

void SignalHistory::accumulate(const Column& column, double left, double right) {
    auto include = [&](int first, int last) {
        for (int y = first; y <= last; ++y) {
            peak[y] = jmax(peak[y], column.levels[y]);
        }
    };
    const auto start = column.sourceStart;
    const auto end = start + hop;
    if (column.traces.empty() || (left <= start && end <= right && column.start == start && column.end == end)) {
        include(0, rows - 1);
        return;
    }

    // A continuous trace crosses every row between its extrema. Clip each channel
    // separately to this pixel so opposite-polarity signals never fill the gap.
    const int first = (int) (jmax(left, (double) column.start) - start);
    const int last = (int) (jmin(right, (double) column.end - 1.) - start);
    for (int offset = 0; offset < (int) column.traces.size(); offset += hop) {
        const auto range = Range<uint8>::findMinAndMax(column.traces.data() + offset + first, last - first + 1);
        include(range.getStart(), range.getEnd());
    }
}

void SignalHistory::blendHeat(Timeline::const_iterator first, double centre) {
    if (centre < first->second->sourceStart + 0.5 * hop) {
        if (first == timeline.begin()) {
            return;
        }
        --first;
    }
    const auto next = std::next(first);
    if (next == timeline.end()) {
        return;
    }
    const auto& a = *first->second;
    const auto& b = *next->second;
    if (a.revision != b.revision || a.pass != b.pass || a.end != b.start || a.sourceStart + hop != b.sourceStart) {
        return;
    }
    const float weight = (float) ((centre - a.sourceStart) / hop - 0.5);
    // Only shade covered pixels. A missing row in either hop is an edge, never a fill.
    for (int y = 0; y < rows; ++y) {
        if (peak[y] && a.levels[y] && b.levels[y]) {
            peak[y] = (uint16) roundToInt(jmap(weight, (float) a.levels[y], (float) b.levels[y]));
        }
    }
}

void SignalHistory::render(Rectangle<int> area) {
    const auto& palette = plot == Plot::Waveform
            ? waveformPalette(lightBackground, waveformRamp) : spectrumPalette(lightBackground);
    const bool soften = plot == Plot::Waveform && lightBackground;
    Image::BitmapData pixels(raster, Image::BitmapData::writeOnly);
    auto first = timeline.lower_bound((int64) std::floor(origin + area.getX() * scale));
    if (first != timeline.begin()) {
        --first;
    }
    for (int x = area.getX(); x < area.getRight(); ++x) {
        const double left = origin + x * scale;
        const double right = origin + (x + 1) * scale;
        while (first != timeline.end() && first->second->end <= left) {
            ++first;
        }
        // At coarse zoom a fresh hop supersedes stale peaks in the same pixel.
        bool fresh = false;
        std::fill(peak.begin(), peak.end(), 0);
        for (auto it = first; it != timeline.end() && it->first < right; ++it) {
            const bool current = it->second->revision == currentRevision && it->second->pass >= firstCurrentPass;
            if (fresh && !current) {
                continue;
            }
            if (current && !fresh && it != first) {
                std::fill(peak.begin(), peak.end(), 0);
            }
            fresh |= current;
            accumulate(*it->second, left, right);
        }
        if (plot == Plot::Waveform && scale < hop && first != timeline.end() && first->first < right) {
            blendHeat(first, (left + right) * 0.5);
        }
        const auto& colours = fresh ? palette.current : palette.stale;
        for (int y = 0; y < rows; ++y) {
            // Lighten the outer row on Mesa without drawing outside the trace.
            int level = peak[y];
            if (soften && level && ((y > 0 && !peak[y - 1]) || (y + 1 < rows && !peak[y + 1]))) {
                level = jmax(1, level * 2 / 3);
            }
            *reinterpret_cast<PixelARGB*>(pixels.getPixelPointer(x, y)) = colours[level];
        }
    }
}

}
