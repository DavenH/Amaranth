#include <queue>

#include "UI/AudioPreview.h"
#include "Playback/StudioKit.h"
#include "Algo/WaveformDensity.h"

namespace Daw {

using namespace juce;

static constexpr int peakFrames = 64;
static constexpr int tileWidth = 256;

void AudioPreview::partition(Tree track) {
    std::vector<Tree> clips;
    for (auto item : track) {
        if (isAudioClip(item)) {
            clips.push_back(item);
        }
    }
    std::stable_sort(clips.begin(), clips.end(), [](Tree a, Tree b) {
        return (double) a["startBeat"] < (double) b["startBeat"];
    });
    using End = std::pair<double, int>;
    std::priority_queue<End, std::vector<End>, std::greater<End>> rows;
    std::vector<Band*> group;
    auto finish = [&] {
        for (auto* band : group) {
            band->count = (int) rows.size();
        }
        group.clear();
        rows = {};
    };
    double end = 0.;
    for (auto clip : clips) {
        const double start = clip["startBeat"];
        if (start >= end - 1.e-9) {
            finish();
        }
        int index = (int) rows.size();
        if (!rows.empty() && rows.top().first <= start + 1.e-9) {
            index = rows.top().second;
            rows.pop();
        }
        const double until = start + (double) clip["lengthBeats"];
        rows.emplace(until, index);
        end = jmax(end, until);
        auto& band = bands[clip["id"]];
        band.index = index;
        group.push_back(&band);
    }
    finish();
}

Rectangle<int> AudioPreview::row(Tree clip, Rectangle<int> track) const {
    const auto it = bands.find(clip["id"]);
    if (it == bands.end()) {
        return track;
    }
    const auto [index, count] = it->second;
    const int top = track.getHeight() * index / count;
    const int bottom = track.getHeight() * (index + 1) / count;
    return track.withY(track.getY() + top).withHeight(jmax(2, bottom - top));
}

void AudioPreview::Peaks::build(AudioAsset::Ptr source) {
    auto& audio = *source->samples;
    const int frames = audio.getNumSamples();
    ranges.reserve((frames + peakFrames - 1) / peakFrames);
    for (int i = 0; i < frames; i += peakFrames) {
        const int length = jmin(peakFrames, frames - i);
        auto range = audio.findMinMax(0, i, length);
        if (audio.getNumChannels() == 2) {
            range = range.getUnionWith(audio.findMinMax(1, i, length));
        }
        ranges.push_back(range);
    }
    ready = true;
}

std::shared_ptr<AudioPreview::Peaks> AudioPreview::prepare(AudioAsset::Ptr source) {
    if (auto it = summaries.find(source->id); it != summaries.end()) {
        return it->second;
    }
    auto peaks = std::make_shared<Peaks>();
    workers.addJob([this, peaks, source] {
        peaks->build(source);
        changed = true;
    });
    return peaks;
}

void AudioPreview::setSource(AudioAsset::Ptr source) {
    summaries.clear();
    tiles.clear();
    if (source) {
        summaries[source->id] = prepare(source);
    }
}

void AudioPreview::refresh(Tree project) {
    bands.clear();
    decltype(summaries) current;
    for (auto track : project) {
        if ((bool) track["audio"]) {
            partition(track);
        } else if ((bool) track["studioKit"] && !track.getChildWithName("instrument").isValid()) {
            for (auto& sound : StudioKit::defaults()) {
                if (!current.count(sound->id)) {
                    current[sound->id] = prepare(sound);
                }
            }
        } else {
            continue;
        }
        for (auto clip : track) {
            auto source = AudioAsset::from(clip);
            if (!source || current.count(source->id)) {
                continue;
            }
            current[source->id] = prepare(source);
        }
    }
    summaries.swap(current);
    for (auto it = tiles.begin(); it != tiles.end();) {
        it = summaries.count(std::get<0>(it->first)) ? std::next(it) : tiles.erase(it);
    }
}

static void paintDensity(Image::BitmapData& pixels, AudioBuffer<float>& audio,
        double firstSample, double step, float gain) {
    const int height = pixels.height;
    const int width = pixels.width;
    Amaranth::PairedWaveformDensity sampler(height);
    ScopedAlloc<float> grid(width * height);
    grid.zero();
    for (int ch = 0; ch < audio.getNumChannels(); ++ch) {
        sampler.addTrace(Buffer<float>(audio, ch), firstSample, step, grid, gain);
    }
    for (int x = 0; x < width; ++x) {
        auto counts = grid.section(x * height, height);
        Amaranth::WaveformDensity::normalize(counts);
        for (int y = 0; y < height; ++y) {
            *pixels.getPixelPointer(x, y) = (uint8) roundToInt(255.f * counts[y]);
        }
    }
}

Image AudioPreview::raster(const Key& key, AudioAsset::Ptr asset, const Peaks* peaks) {
    const auto& [id, step, number, height, gain] = key;
    auto& audio = *asset->samples;
    const int frames = audio.getNumSamples();
    const int first = number * tileWidth;
    const int width = jmin(tileWidth, (int) std::ceil(frames / step) - first);
    Image result(Image::SingleChannel, width, height, true, SoftwareImageType());
    Image::BitmapData pixels(result, Image::BitmapData::writeOnly);
    if (!peaks) {
        paintDensity(pixels, audio, first * step, step, gain);
        return result;
    }
    Amaranth::WaveformDensity density(height);
    for (int x = 0; x < width; ++x) {
        const double start = jmin(frames - 1., (first + x) * step);
        const double end = jmin(frames - 1., (first + x + 1) * step);
        const int base = (int) start;
        const int count = (int) std::ceil(end) - base + 1;
        Range<float> range;
        if (step >= peakFrames) {
            range = peaks->ranges[base / peakFrames];
            for (int i = base / peakFrames + 1; i <= (int) end / peakFrames; ++i) {
                range = range.getUnionWith(peaks->ranges[i]);
            }
        } else {
            range = audio.findMinMax(0, base, count);
            if (audio.getNumChannels() == 2) {
                range = range.getUnionWith(audio.findMinMax(1, base, count));
            }
        }
        const int bottom = density.sampleRow(gain * range.getStart());
        for (int y = density.sampleRow(gain * range.getEnd()); y <= bottom; ++y) {
            *pixels.getPixelPointer(x, y) = 168;
        }
    }
    return result;
}

std::shared_ptr<AudioPreview::Tile> AudioPreview::tile(const Key& key, AudioAsset::Ptr asset, bool detailed) {
    auto& entry = tiles[key];
    if (!entry) {
        entry = std::make_shared<Tile>();
        entry->mask = raster(key, asset, summaries.at(asset->id).get());
    }
    entry->used = ++serial;
    // A working set larger than the cache must not continually evict visible
    // detail and schedule another repaint. Overflow stays at peak quality.
    if (tiles.size() > 256) {
        auto oldest = std::min_element(tiles.begin(), tiles.end(), [](const auto& a, const auto& b) {
            return a.second->used < b.second->used;
        });
        if (oldest->second->used > previousPaint) {
            auto peaks = entry;
            tiles.erase(key);
            return peaks;
        }
        tiles.erase(oldest);
    }
    if (detailed && !entry->requested && workers.getNumJobs() < 16) {
        entry->requested = true;
        workers.addJob([this, key, asset, target = std::weak_ptr<Tile>(entry)] {
            if (auto result = target.lock()) {
                result->detail = raster(key, asset, nullptr);
                result->ready = true;
            }
            changed = true;
        });
    }
    return entry;
}

static void waveformRamp(PixelARGB (&ramp)[256], Colour tint, AudioPreview::Style style) {
    if (style == AudioPreview::Style::Sample) {
        for (int i = 0; i < 256; ++i) {
            ramp[i] = tint.withAlpha((uint8) i).getPixelARGB();
        }
        return;
    }

    // Move sparse crossings toward indigo along the shorter hue arc. Keep
    // the track saturation so muted clips stay muted.
    const bool light = style == AudioPreview::Style::MesaClip;
    float arc = 0.64f - tint.getHue();
    if (arc > 0.5f) {
        arc -= 1.f;
    }
    const auto band = [tint, arc](float distance, float brightness) {
        return tint.withRotatedHue(arc * distance).withBrightness(brightness);
    };
    const auto edge = band(1.f, light ? 0.72f : 0.40f);
    const auto peak = light ? Colour(0xff30212b) : Colour(0xfff3f1e8);
    ColourGradient gradient(edge.withAlpha(0.f), 0.f, 0.f, peak, 1.f, 0.f, false);
    gradient.addColour(0.25, edge.withAlpha(0.86f));
    gradient.addColour(0.42, band(0.77f, light ? 0.67f : 0.39f));
    gradient.addColour(0.64, band(0.32f, light ? 0.62f : 0.53f));
    gradient.addColour(0.81, band(0.12f, light ? 0.58f : 0.75f));
    gradient.addColour(0.90, tint);
    gradient.addColour(0.97, tint.interpolatedWith(peak, 0.46f));
    gradient.createLookupTable(ramp, 256);
}

const Image& AudioPreview::Tile::image(Colour tint, Style requestedStyle) {
    const bool detailed = ready.load();
    // A temporary min/max mask has no density information.
    const auto nextStyle = detailed ? requestedStyle : Style::Sample;
    if (coloured.isValid() && colour == tint && style == nextStyle && detailed == refined) {
        return coloured;
    }
    refined = detailed;
    colour = tint;
    style = nextStyle;
    const auto& coverage = detailed ? detail : mask;
    Image::BitmapData input(coverage, Image::BitmapData::readOnly);
    coloured = Image(Image::ARGB, input.width, input.height, false, SoftwareImageType());
    Image::BitmapData output(coloured, Image::BitmapData::writeOnly);
    PixelARGB ramp[256];
    waveformRamp(ramp, tint, style);
    for (int y = 0; y < input.height; ++y) {
        const auto* src = input.getLinePointer(y);
        auto* dest = reinterpret_cast<PixelARGB*>(output.getLinePointer(y));
        for (int x = 0; x < input.width; ++x) {
            dest[x] = ramp[src[x]];
        }
    }
    return coloured;
}

void AudioPreview::paint(Graphics& g, Tree clip, Rectangle<int> area, Colour tint,
        double offset, double framesPerPoint, Style style) {
    paint(g, AudioAsset::from(clip), area, tint, offset, framesPerPoint,
            Decibels::decibelsToGain((float) clip["gain"]), style);
}

void AudioPreview::paint(Graphics& g, AudioAsset::Ptr asset, Rectangle<int> area, Colour tint,
        double offset, double framesPerPoint, float gain, Style style) {
    const auto visible = g.getClipBounds().getIntersection(area);
    if (!asset || visible.isEmpty() || !summaries.count(asset->id) || !summaries.at(asset->id)->ready) {
        return;
    }
    const double scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const double step = framesPerPoint / scale;
    const int height = jlimit(2, 256, roundToInt(area.getHeight() * scale));
    const auto first = jmax(0, (int) ((offset + (visible.getX() - area.getX()) * framesPerPoint) / step / tileWidth));
    const auto last = jmin((double) asset->samples->getNumSamples(),
            offset + (visible.getRight() - area.getX()) * framesPerPoint);
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(area);
    g.setOpacity(1.f);
    for (int i = first; i * tileWidth * step < last; ++i) {
        const Key key { asset->id, step, i, height, gain };
        const auto image = tile(key, asset, area.getHeight() >= 20 && refineAt == 0.);
        const auto x = area.getX() + (i * tileWidth - std::round(offset / step)) / scale;
        g.drawImageTransformed(image->image(tint, style),
                AffineTransform::scale((float) (1. / scale), (float) area.getHeight() / height)
                        .translated((float) x, (float) area.getY()));
    }
}

void AudioPreview::zooming() {
    if (!summaries.empty()) {
        refineAt = Time::getMillisecondCounterHiRes() + 90.;
    }
}

bool AudioPreview::updated() {
    if (refineAt > 0. && Time::getMillisecondCounterHiRes() >= refineAt) {
        refineAt = 0.;
        return true;
    }
    return changed.exchange(false);
}

}
