#include "AboutPresentation.h"
#include "CycleVersion.h"

namespace AboutPresentation {

Frame frame(int width, int height) {
    juce::Rectangle<int> content(0, 0, width, height);
    content.reduce(50, 20);
    const auto logo = content.removeFromTop(120);
    content.reduce(20, 0);
    const auto version = content.removeFromTop(25);
    content.removeFromTop(20);
    const auto attribution = content.removeFromTop(25);
    juce::Rectangle<int> bottom(0, height - 60, width, 60);
    bottom.reduce(width / 2 - 60, 12);
    return { logo, version, attribution, bottom };
}

juce::Colour textInk() {
    return juce::Colour::greyLevel(0.75f);
}

juce::String versionLine(int build) {
    return juce::String("Cycle v") + CYCLE_VERSION_STRING + " build " + juce::String(build);
}

}
