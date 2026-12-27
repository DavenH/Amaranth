#include <UI/CompressorTransfer.h>
#include <Audio/CycleDsp/LinkedCompressor.h>

#include "Processor.h"

namespace Effects {

// Delay the audio by one smoothing window. Hold each peak's required gain
// through that window so the ramp reaches the ceiling before the peak exits.
class PeakLimiter {
public:
    int prepare(double rate) {
        size = jmax(1, roundToInt(rate * 0.002));
        history.setSize(3, size);
        release = 1.f - (float) std::exp(-1. / (0.06 * rate));
        reset();
        return size;
    }

    void reset() {
        history.clear();
        FloatVectorOperations::fill(history.getWritePointer(2), 1.f, size);
        total = size;
        gain = 1;
        hold = 0;
        position = 0;
    }

    void process(AudioBuffer<float>& audio, float ceiling) {
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getWritePointer(1);
        auto* gains = history.getWritePointer(2);
        auto* l = history.getWritePointer(0);
        auto* r = history.getWritePointer(1);
        for (int i = 0; i < audio.getNumSamples(); ++i) {
            const float peak = jmax(std::abs(left[i]), std::abs(right[i]));
            const float target = peak > ceiling ? ceiling / peak : 1.f;
            if (target <= gain) {
                gain = target;
                hold = size;
            } else if (hold > 0) {
                --hold;
            } else {
                gain = jmin(target, gain + release * (1 - gain));
            }
            total += (double) gain - gains[position];
            gains[position] = gain;
            std::swap(left[i], l[position]);
            std::swap(right[i], r[position]);
            const float delayedPeak = jmax(std::abs(left[i]), std::abs(right[i]));
            const float bound = delayedPeak > ceiling ? ceiling / delayedPeak : 1.f;
            const float applied = jmin(bound, (float) (total / size));
            left[i] *= applied;
            right[i] *= applied;
            position = (position + 1) % size;
        }
    }

private:
    AudioBuffer<float> history;
    int size {};
    int position {};
    int hold {};
    float release {};
    float gain {};
    double total {};
};

class Maximizer final : public Processor {
public:
    Maximizer() : Processor("Multiband compression", 3, {
        { "low", "Low threshold", "dB", -60, 0, -18 },
        { "mid", "Mid threshold", "dB", -60, 0, -18 },
        { "high", "High threshold", "dB", -60, 0, -18 },
        { "lowRatio", "Low ratio", ":1", 1, 20, 3, 0.1f, 0.45f },
        { "midRatio", "Mid ratio", ":1", 1, 20, 3, 0.1f, 0.45f },
        { "highRatio", "High ratio", ":1", 1, 20, 2, 0.1f, 0.45f },
        { "lowGain", "Low makeup", "dB", -12, 18, 0 },
        { "midGain", "Mid makeup", "dB", -12, 18, 0 },
        { "highGain", "High makeup", "dB", -12, 18, 0 },
        { "attack", "Attack", "ms", 0.1f, 100, 10, 0.1f, 0.4f },
        { "release", "Release", "ms", 10, 1000, 150, 1, 0.5f },
        { "drive", "Drive", "dB", 0, 24, 4 },
        { "lower", "Low split", "Hz", 40, 800, 180, 1, 0.5f },
        { "upper", "High split", "Hz", 1000, 12000, 3200, 1, 0.5f },
        { "ceiling", "Ceiling", "dB", -12, 0, -1 }
    }) {}

    double getTailLengthSeconds() const override { return 0.25; }
    int revision() const override { return generation.load(); }

    void prepareToPlay(double rate, int frames) override {
        for (auto& filter : crossovers) {
            filter.prepare({ rate, (uint32) frames, 2 });
        }
        crossovers[2].setType(dsp::LinkwitzRileyFilterType::allpass);
        for (int i = 0; i < 3; ++i) {
            bands[i].setSize(2, frames);
            compressors[i].prepare(rate, frames);
        }
        setLatencySamples(limiter.prepare(rate));
    }

    void reset() override {
        for (auto& compressor : compressors) {
            compressor.reset();
        }
        for (auto& filter : crossovers) {
            filter.reset();
        }
        limiter.reset();
    }

    void process(AudioBuffer<float>& audio) override {
        audio.applyGain(Decibels::decibelsToGain(value(11)));
        split(audio);
        audio.clear();
        bool changed = false;
        for (int i = 0; i < 3; ++i) {
            compressors[i].configure(value(i), value(i + 3), value(9), value(10), value(i + 6));
            auto& band = bands[i];
            const float gain = compressors[i].process(band.getWritePointer(0), band.getWritePointer(1),
                    audio.getNumSamples());
            const int reduction = roundToInt(-10 * Decibels::gainToDecibels(gain));
            changed |= reduction != reductions[i].exchange(reduction);
            for (int c = 0; c < 2; ++c) {
                audio.addFrom(c, 0, band, c, 0, audio.getNumSamples());
            }
        }
        if (changed) {
            ++generation;
        }
        limiter.process(audio, Decibels::decibelsToGain(value(14)));
    }

    void draw(const Plot& plot) override {
        auto& g = plot.g;
        constexpr const char* names[] = { "Low", "Mid", "High" };
        const float stride = (plot.bounds.getWidth() + 16) / 3;
        for (int i = 0; i < 3; ++i) {
            const auto cell = plot.bounds.withWidth(stride - 16).translated(i * stride, 0);
            const auto area = cell.reduced(1).withTrimmedRight(5);
            const Plot band { g, area, cell };
            band.grid(20, 20, 4, 4);
            drawBand(band, i);
            g.setFont(FontOptions(16.f, Font::bold));
            g.setColour(Colour(0xffe2e8ef));
            g.drawText(names[i], cell.reduced(10, 8), Justification::topLeft);
            const float reduction = reductions[i].load() * 0.1f;
            g.setColour(plot.accent(0.9f));
            g.setFont(FontOptions(13.f));
            g.drawText(String(0.f - reduction, 1) + " dB", cell.reduced(10, 8).withTrimmedTop(20),
                    Justification::topLeft);
            g.fillRect(cell.withLeft(area.getRight() + 1).withHeight(area.getHeight() * jmin(1.f, reduction / 30)));
        }
    }

private:
    void drawBand(const Plot& band, int index) const {
        const Amaranth::CompressorTransfer curve {
            band.area, value(index), value(index + 3), value(index + 6)
        };
        auto& g = band.g;
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(band.area.toNearestInt());
        g.setColour(Colour(0xff566272));
        g.drawLine({ band.area.getBottomLeft(), band.area.getTopRight() });
        band.trace(curve.response(), band.area.getBottom());
        g.setColour(band.accent(0.92f));
        g.fillEllipse(Rectangle<float>(6, 6).withCentre(curve.knee()));
    }

    void split(const AudioBuffer<float>& audio) {
        crossovers[0].setCutoffFrequency(value(12));
        const float upper = jmin(value(13), (float) getSampleRate() * 0.45f);
        crossovers[1].setCutoffFrequency(upper);
        crossovers[2].setCutoffFrequency(upper);
        for (int c = 0; c < 2; ++c) {
            auto* input = audio.getReadPointer(c);
            auto* low = bands[0].getWritePointer(c);
            auto* mid = bands[1].getWritePointer(c);
            auto* high = bands[2].getWritePointer(c);
            for (int i = 0; i < audio.getNumSamples(); ++i) {
                float rest = 0;
                crossovers[0].processSample(c, input[i], low[i], rest);
                crossovers[1].processSample(c, rest, mid[i], high[i]);
                // Match the phase of the upper crossover on the low path.
                low[i] = crossovers[2].processSample(c, low[i]);
            }
        }
    }

    dsp::LinkwitzRileyFilter<float> crossovers[3];
    AudioBuffer<float> bands[3];
    CycleDsp::LinkedCompressor compressors[3];
    PeakLimiter limiter;
    std::atomic<int> reductions[3] { 0, 0, 0 };
    std::atomic<int> generation {};
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Maximizer(); }
