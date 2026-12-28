#pragma once

#include <functional>

#include "JuceHeader.h"
#include "../IConsole.h"

class ConsoleState {
public:
    struct Metadata {
        juce::String name;
        juce::String author;
    };

    struct Snapshot {
        juce::String text;
        juce::String keys;
        MouseUsage usage;
        float opacity { 1.f };
        int priority { 10 };
    };

    struct Transition {
        bool accepted {};
        int timerMs {};
        bool repaint {};
        bool urgent {};
    };

    using MetadataProvider = std::function<Metadata()>;

    const Snapshot& snapshot() const;
    Transition write(const juce::String& text, int priority = IConsole::DefaultPriority);
    Transition tick(const Metadata& metadata);
    Transition tick(const MetadataProvider& metadata);
    Transition reset(const Metadata& metadata);
    Transition reset(const MetadataProvider& metadata);
    Transition refreshIdleMetadata(const Metadata& metadata);

    void setKeys(const juce::String& keys);
    void setMouseUsage(const MouseUsage& usage);

private:
    void applyMetadata(const Metadata& metadata);
    void applyIdleMetadata(const Metadata& metadata);

    bool firstCallback { true };
    bool fading {};
    // Priority 10 can be an admitted message, not just the idle document fallback.
    bool activeMessage {};

    Snapshot current;
};
