#pragma once

#include <Obj/Ref.h>
#include <UI/IConsole.h>
#include <UI/Presentation/ConsoleState.h>

#include "JuceHeader.h"

class ResizerPullout;

class Console :
        public juce::Component
    ,   public juce::Timer
    ,   public IConsole {
public:
    explicit Console(SingletonRepo* repo);

    void timerCallback() override;
    void paint(juce::Graphics& g) override;
    void setKeys(const juce::String& keys) override;
    void write(const juce::String& str, int priority) override;
    void setMouseUsage(const MouseUsage& usage) override;
    void setMouseUsage(bool left, bool right, bool scroll, bool middle) override;

    void init() override;
    void reset() override;
    void resized() override;
    void addPullout();

private:
    ConsoleState::Metadata metadata();
    void applyTransition(const ConsoleState::Transition& transition);

    ConsoleState consoleState;
    juce::Image mouseparts;

    Ref<ResizerPullout> pullout;
};
