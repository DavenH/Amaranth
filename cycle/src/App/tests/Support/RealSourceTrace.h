#pragma once

#include <vector>

#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>

#include "../../../Audio/SynthAudioSource.h"

namespace RealSourceTestSupport {
    constexpr int blockSize = 256;
    constexpr int traceBlocks = 512;
    constexpr int64 randomSeed = 9321;
    constexpr int initialModWheel = 32;

    struct Constant {
        int key;
        double value;
    };

    const std::vector<Constant>& integerConstants();
    const std::vector<Constant>& realConstants();
    juce::var captureConfiguration(SingletonRepo& repo);
    void configureHeadless(SingletonRepo& repo, const juce::var& configuration);
    juce::var presetRoot(const char* name);
    juce::var section(const juce::var& root, const char* name);
    void prepareSource(SingletonRepo& repo, double sampleRate, int initialModWheelValue);
    juce::var renderTrace(SingletonRepo& repo);
    juce::var readOracle();
    void compareTrace(const juce::var& actual, const juce::var& expected);
}
