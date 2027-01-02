#include <Audio/CycleDsp/LinkedCompressor.h>

#include "MaximizerBand.h"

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

static std::vector<Control> maximizerControls() {
    std::vector<Control> controls {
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
    };
    for (int band = 0; band < 3; ++band) {
        controls[band].caption = "Threshold";
        controls[band + 3].caption = "Ratio";
        controls[band + 6].caption = "Makeup";
    }
    for (String name : { "Low", "Mid", "High" }) {
        const auto id = name.toLowerCase();
        controls.push_back({ id + "Knee", name + " knee", "dB", 0, 36, 12, 0.1f, 1, true });
        controls.push_back({ id + "BendX", name + " bend X", "", 0, 1, 0.5f, 0.001f, 1, true });
        controls.push_back({ id + "BendY", name + " bend Y", "", 0, 1, 0.5f, 0.001f, 1, true });
        controls.push_back({ id + "Sharpness", name + " sharpness", "", 0, 1,
                (float) Amaranth::ControlBend::defaultSharpness, 0.001f, 1, true });
    }
    return controls;
}

class Maximizer final : public Processor {
public:
    Maximizer() : Processor(9, maximizerControls()) {
        program("Default", {});
        program("Transparent Master", { {"drive", 1}, {"lowRatio", 1.3f}, {"midRatio", 1.2f},
                {"highRatio", 1.3f}, {"attack", 24}, {"release", 230}, {"midKnee", 24} });
        program("Mix Glue", { {"drive", 2}, {"lowRatio", 1.7f}, {"midRatio", 1.6f}, {"highRatio", 1.5f},
                {"lowKnee", 24}, {"midKnee", 24}, {"highKnee", 24}, {"attack", 32}, {"release", 260} });
        program("Drum Punch", { {"low", -22}, {"lowRatio", 4}, {"midRatio", 4}, {"attack", 28},
                {"release", 76}, {"upper", 4600}, {"midBendX", 0.65f}, {"midBendY", 0.32f} });
        program("Bass Control", { {"drive", 1}, {"lower", 135}, {"low", -24}, {"lowRatio", 5},
                {"lowGain", 3}, {"midRatio", 1}, {"highRatio", 1}, {"attack", 8}, {"release", 190} });
        program("Vocal Forward", { {"lower", 245}, {"upper", 6200}, {"mid", -24}, {"midGain", 4},
                {"high", -27}, {"highRatio", 4}, {"drive", 2}, {"attack", 4}, {"release", 96} });
        program("Loud & Dense", { {"drive", 8}, {"lowRatio", 4}, {"midRatio", 4}, {"highRatio", 3},
                {"lowGain", 3}, {"midGain", 3}, {"highGain", 3}, {"attack", 3}, {"release", 80} });
        program("Hard Clamp", { {"lowRatio", 12}, {"midRatio", 12}, {"highRatio", 12}, {"lowKnee", 1},
                {"midKnee", 1}, {"highKnee", 1}, {"attack", 0.4f}, {"release", 55}, {"drive", 7} });
        program("Neutral", { {"drive", 0}, {"lowRatio", 1}, {"midRatio", 1}, {"highRatio", 1}, {"ceiling", 0} });
    }

    int dialPosition(int index) const override {
        // Three band strips, then drive, crossovers, timing and ceiling.
        constexpr int positions[] { 0, 3, 6, 1, 4, 7, 2, 5, 8, 12, 13, 9, 10, 11, 14 };
        return positions[index];
    }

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
        prepareLatency(frames, limiter.prepare(rate));
    }

    void reset() override {
        Processor::reset();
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
            using Band = MaximizerBand;
            auto& settings = parametersByBand[i];
            compressors[i].configure(settings.value(Band::Threshold), settings.value(Band::Ratio),
                    value(9), value(10), settings.value(Band::Makeup), settings.value(Band::Width), settings.bend());
            auto& band = bands[i];
            const float gain = compressors[i].process(band.getWritePointer(0), band.getWritePointer(1),
                    audio.getNumSamples());
            const int reduction = roundToInt(-10 * Decibels::gainToDecibels(gain));
            changed |= reduction != settings.reduction.exchange(reduction);
            for (int c = 0; c < 2; ++c) {
                audio.addFrom(c, 0, band, c, 0, audio.getNumSamples());
            }
        }
        if (changed) {
            ++generation;
        }
        limiter.process(audio, Decibels::decibelsToGain(value(14)));
    }

    std::unique_ptr<Component> createOverlay(Component&) override {
        return createMaximizerEditor(parametersByBand, plotHeight());
    }

private:
    void split(const AudioBuffer<float>& audio) {
        const float lower = value(12);
        const float upper = jmin(value(13), (float) getSampleRate() * 0.45f);
        if (lower != crossovers[0].getCutoffFrequency()) {
            crossovers[0].setCutoffFrequency(lower);
        }
        if (upper != crossovers[1].getCutoffFrequency()) {
            crossovers[1].setCutoffFrequency(upper);
            crossovers[2].setCutoffFrequency(upper);
        }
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
    MaximizerBand parametersByBand[3] {
        { state, "low", "Low" }, { state, "mid", "Mid" }, { state, "high", "High" }
    };
    std::atomic<int> generation {};
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Maximizer(); }
