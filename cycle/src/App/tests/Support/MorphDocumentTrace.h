#pragma once

#include <array>
#include <atomic>

#include <Inter/MorphPositioner.h>

#include "RealSourceTrace.h"
#include "../../../Audio/ModulationService.h"

class Multisample;

namespace MorphDocumentTestSupport {
    juce::var sampleState(Multisample& samples);
    juce::var approvedModelExpected(const juce::var& original, const juce::String& name, const juce::var& approved);
    juce::var positionState(const MorphPosition& position);
    juce::var feedbackState(const ModulationService::Feedback& feedback);
    juce::var workState(SingletonRepo& repo);
    juce::var workDifference(const juce::var& before, const juce::var& after);

    // Observe, then delegate to the genuine source. No routing or voice behavior is replaced.
    class RouteRecorder final : public ModulationService::Sink {
    public:
        struct Event {
            int phase;
            float value;
            int voice;
            int output;
            int dimension;
        };

        explicit RouteRecorder(SynthAudioSource& source);
        void deliver(float value, int voice, int output, int dimension) override;
        void clear();
        juce::var writeJSON() const;

        int phase { -1 };
        int count {};
        std::array<Event, 2048> events {};

    private:
        SynthAudioSource& source;
    };

    // Counting is test instrumentation. The original delegate's Yellow read is not atomic.
    class PositionReads final : public MorphPositioner {
    public:
        explicit PositionReads(MorphPositioner& delegate);
        MorphPosition getMorphPosition() override;
        MorphPosition getOffsetPosition(bool withDepths) override;
        int getPrimaryDimension() override;
        bool usesLineDepthFor(int dimension) override;
        float getDepth(int dimension) override;
        float getValue(int dimension) override;
        float getYellow() override;
        float getRed() override;
        float getBlue() override;
        float getDistortedTime(int channel) override;
        void clear();
        juce::var writeJSON() const;

    private:
        MorphPositioner& delegate;
        std::atomic<int> positions { 0 };
        std::atomic<int> offsets { 0 };
        std::atomic<int> yellow { 0 };
        std::atomic<int> other { 0 };
    };
}
