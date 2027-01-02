#pragma once

#include <Audio/WaveshaperTransfer.h>

#include "Processor.h"
#include "TailEnvelope.h"

namespace Effects {

struct Knot {
    float x;
    float y;
    float sharpness = 0.6f;

    bool operator==(const Knot& other) const {
        return x == other.x && y == other.y && sharpness == other.sharpness;
    }
};

using Contour = std::vector<Knot>;

struct Impulse {
    AudioBuffer<float> audio;
    String fileName;
    double rate {};
    float displayPeak {};
};

struct DistortionModel {
    Contour shape { { 0, 0 }, { 0.26f, 0.38f }, { 0.58f, 0.8f }, { 1, 1 } };
    Contour body { { 0, 1 }, { 0.035f, 0.42f }, { 0.08f, -0.22f }, { 0.17f, 0.1f },
            { 0.32f, -0.04f }, { 0.62f, 0.012f }, { 1, 0 } };
    std::shared_ptr<const Impulse> imported;

    TailEnvelope gain = TailEnvelope::flat();
    bool modelled {};
    bool direct() const { return imported && !modelled; }
    static StringArray lengths();
    static int samples(int index);
    bool fit(int length);
    bool importFile(const File& file);
    ValueTree save() const;
    static DistortionModel load(const ValueTree& state);
    void bodyPreview(Buffer<float> samples) const;
    void transfer(WaveshaperTransfer& table) const;
    void impulse(Impulse& result, int length, float cut, std::vector<float>* responseDb = nullptr) const;
};

constexpr int stageTop = 11;
constexpr int stageHeaderHeight = stageTop + 42;

struct ShaperPeaks {
    std::atomic<bool> watching {};
    std::atomic<float> positive {};
    std::atomic<float> negative {};

    void clear() {
        positive.store(0, std::memory_order_relaxed);
        negative.store(0, std::memory_order_relaxed);
    }

    void measure(Buffer<float> samples) {
        if (!watching.load(std::memory_order_relaxed)) {
            return;
        }
        float low, high;
        samples.minmax(low, high);
        if (high > positive.load(std::memory_order_relaxed)) {
            positive.store(high, std::memory_order_relaxed);
        }
        if (-low > negative.load(std::memory_order_relaxed)) {
            negative.store(-low, std::memory_order_relaxed);
        }
    }
};

struct DistortionState {
    ShaperPeaks input;
    DistortionModel snapshot() const;
    void replace(DistortionModel model);
    TailEnvelope gain() const;
    void replaceGain(TailEnvelope gain);

    mutable CriticalSection lock;
    DistortionModel model;
    std::atomic<int> edits {};
};

std::unique_ptr<Component> createDistortionEditor(Processor&, DistortionState&, Component&);

}
