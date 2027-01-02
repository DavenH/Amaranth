#include "EqualizerCore.h"

#include <Algo/IIR.h>
#include <Audio/Filters/Butterworth.h>

#include <algorithm>
#include <cmath>

namespace CycleDsp {

class EqualizerCore::Band {
public:
    Band(int channelCount, int index) :
            iir(channelCount)
        ,   index(index)
        ,   settling(channelCount) {}

    void configure(double sampleRate, float frequency, float gainDecibels, float q) {
        if (index == 0) {
            lowShelf.setup(q > 0 ? 2 : 1, sampleRate, frequency, gainDecibels);
            cascade = &lowShelf;
        } else if (index == bandCount - 1) {
            highShelf.setup(q > 0 ? 2 : 1, sampleRate, frequency, gainDecibels);
            cascade = &highShelf;
        } else {
            double centre = frequency;
            double width = frequency * 0.7f;
            if (q > 0) {
                // BandPassTransform takes the arithmetic midpoint of the two edges.
                // Invert its bilinear mapping to put the response peak at frequency.
                const double radians = MathConstants<double>::twoPi / sampleRate;
                const double omega = frequency * radians;
                const double halfWidth = std::atan(std::sin(omega) / (2 * q));
                centre = std::acos(std::cos(omega) * std::cos(halfWidth)) / radians;
                width = 2 * halfWidth / radians;
            }
            bandShelf.setup(1, sampleRate, centre, width, gainDecibels);
            cascade = &bandShelf;
        }

        iir.updateFromCascade(*cascade);
        if (flat && gainDecibels != 0.f && std::all_of(settling.begin(), settling.end(), [](int n) { return n == 0; })) {
            iir.clear();
        }
        flat = gainDecibels == 0.f;
    }

    void process(int channel, Buffer<float> samples) {
        auto& remaining = settling[(size_t) channel];
        if (!flat) {
            remaining = 2;
            iir.process(channel, samples);
            return;
        }
        if (remaining == 0) {
            return;
        }

        // A gain change leaves a residual in the biquad. Let it decay
        // until two consecutive outputs follow the input within -160 dB.
        constexpr float floor = 1.e-8f;
        const int last = samples.size() - 1;
        const float previous = last > 0 ? samples[last - 1] : 0.f;
        const float finalInput = samples[last];
        iir.process(channel, samples);
        if (last > 0) {
            remaining = std::abs(samples[last - 1] - previous) <= floor ? 1 : 2;
        }
        remaining = std::abs(samples[last] - finalInput) <= floor ? remaining - 1 : 2;
    }

    void clear() {
        iir.clear();
        std::fill(settling.begin(), settling.end(), 0);
    }

    float responseMagnitude(double normalizedFrequency) const {
        return cascade != nullptr
                ? static_cast<float>(std::abs(cascade->response(normalizedFrequency)))
                : 1.f;
    }

    Dsp::SimpleFilter<Dsp::Butterworth::LowShelf<2>> lowShelf;
    Dsp::SimpleFilter<Dsp::Butterworth::BandShelf<2>> bandShelf;
    Dsp::SimpleFilter<Dsp::Butterworth::HighShelf<2>> highShelf;
    Dsp::Cascade* cascade {};
    IIR iir;
    int index;
    bool flat = true;
    std::vector<int> settling;
};

EqualizerCore::EqualizerCore(int channels) : channelCount(std::max(1, channels)) {
    bands.reserve(bandCount);
    for (int index = 0; index < bandCount; ++index) {
        bands.push_back(std::make_unique<Band>(channelCount, index));
    }
}

EqualizerCore::~EqualizerCore() = default;

void EqualizerCore::configureBand(
        int bandIndex,
        double nextSampleRate,
        float frequency,
        float gainDecibels,
        float q) {
    if (bandIndex < 0 || bandIndex >= bandCount) {
        return;
    }

    sampleRate = std::max(1.0, nextSampleRate);
    const float limitedFrequency = std::clamp(
            frequency,
            20.f,
            static_cast<float>(sampleRate * 0.45));
    bands[(size_t) bandIndex]->configure(
            sampleRate,
            limitedFrequency,
            std::clamp(gainDecibels, -30.f, 30.f), q);
}

void EqualizerCore::process(int channel, Buffer<float> samples) {
    if (channel < 0 || channel >= channelCount || samples.empty()) {
        return;
    }

    for (const auto& band : bands) {
        band->process(channel, samples);
    }
}

void EqualizerCore::clear() {
    for (const auto& band : bands) {
        band->clear();
    }
}

float EqualizerCore::responseDecibels(double frequency) const {
    const double normalizedFrequency = std::clamp(frequency / sampleRate, 0.0, 0.5);
    double magnitude = 1.0;
    for (const auto& band : bands) {
        magnitude *= band->responseMagnitude(normalizedFrequency);
    }

    return static_cast<float>(20.0 * std::log10(std::max(1.0e-9, magnitude)));
}

}
