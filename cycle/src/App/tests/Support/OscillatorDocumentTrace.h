#pragma once

#include <array>
#include <functional>

#include "App/tests/Support/RealSourceTrace.h"

namespace OscillatorDocumentTestSupport {
    struct ControllerLog {
        struct Event {
            int block;
            int controller;
            int value;
            float lengthAtDispatch;
            float gainAtDispatch;
        };

        void clear();
        juce::var writeJSON() const;

        int block { -1 };
        int count {};
        std::array<Event, 128> events {};
    };

    // The existing controller-observer boundary delegates all voice behavior unchanged.
    class ControllerObservingVoice final : public SynthesizerVoice {
    public:
        ControllerObservingVoice(SingletonRepo& repo, ControllerLog& log);
        void controllerMoved(int controller, int value) override;

    private:
        ControllerLog& log;
    };

    juce::var sourceState(SynthAudioSource& source);
    juce::var renderSourceTrace(SingletonRepo& repo, ControllerLog& controllers,
                               const ControllerObservingVoice& observer,
                               const std::function<void(int)>& command,
                               const std::function<juce::var(int)>& checkpoint);
}
