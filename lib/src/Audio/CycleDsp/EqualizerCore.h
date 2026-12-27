#pragma once

#include <Array/Buffer.h>

#include <memory>
#include <vector>

namespace CycleDsp {

class EqualizerCore {
public:
    static constexpr int bandCount = 5;

    explicit EqualizerCore(int channelCount);
    ~EqualizerCore();

    // Positive Q selects centred parametric bells and second-order shelves. Zero retains Cycle voicing.
    void configureBand(int bandIndex, double sampleRate, float frequency, float gainDecibels,
            float q = 0.f);
    void process(int channel, Buffer<float> samples);
    void clear();
    float responseDecibels(double frequency) const;

private:
    class Band;

    int channelCount;
    double sampleRate { 44100.0 };
    std::vector<std::unique_ptr<Band>> bands;
};

}
