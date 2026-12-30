#pragma once

#include "Project/Project.h"

namespace Daw {

struct Theme;

// Display values from detached scores. The live controls stay bound to the project.
struct HistoryChange {
    enum class Display { Text, Gain, Slider, Automation, Placement };
    struct Value {
        juce::String text;
        double number = 0.;
        std::shared_ptr<const Phrase> curve;
        juce::String detail;
        double length = 0.;
    };

    static juce::String summary(const juce::String& key, const juce::var&);
    static Value linkedClips(const juce::var& track, const juce::var& clip);
    static std::vector<HistoryChange> compare(const juce::var& before, const juce::var& after);
    static void paintParameter(juce::Graphics&, const Theme&, juce::Rectangle<int>, const juce::var&);
    juce::String difference() const;
    void paint(juce::Graphics&, const Theme&, juce::Rectangle<int> area) const;

    juce::String subject;
    juce::String label;
    Value before;
    Value after;
    Display display = Display::Text;
    juce::Range<double> range;
};

}
