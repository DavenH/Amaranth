#include <UI/Presentation/CalloutPresentation.h>
#include <UI/Presentation/JustifiedTextPresentation.h>

#include "GeneralControlsPresentation.h"

namespace GeneralControlsPresentation {

std::vector<Slot> originalSlots() {
    std::vector<Slot> result;
    for (int count : { 4, 4, 3, 2 }) {
        result.push_back({ CalloutPresentation::expandedSize(count), false });
    }
    return result;
}

Frame frame(int width, int height, const std::vector<Slot>& slots) {
    constexpr int padding = 10;
    constexpr int buttonSize = 24;
    constexpr int calloutMinWidth = buttonSize + 2 * padding;
    int rawWidth = 0;
    for (const auto& slot : slots) {
        rawWidth += slot.expandedSize;
    }
    const float spacer = juce::jmax(float(padding), (width - rawWidth) / float(slots.size() + 1));
    int position = int(spacer);
    const int y = height / 2 - 10;
    Frame result;
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const auto& slot = slots[index];
        const int remaining = int(slots.size() - 1 - index) * calloutMinWidth;
        const bool expanded = position + slot.expandedSize + remaining < width && !slot.alwaysCollapsed;
        result.callouts.emplace_back(position, y, expanded ? slot.expandedSize + 3 : buttonSize, buttonSize);
        if (expanded) {
            position += slot.expandedSize + spacer;
        } else {
            position += calloutMinWidth;
        }
    }
    return result;
}

Frame frame(int width, int height) {
    return frame(width, height, originalSlots());
}

Caption caption(const Frame& frame, Cluster cluster, int availableWidth) {
    const auto index = static_cast<std::size_t>(cluster);
    if (index >= frame.callouts.size()) {
        return {};
    }
    const auto& bounds = frame.callouts[index];
    const int buttonSize = bounds.getHeight();
    const auto span = captionSpan(cluster);
    const auto source = bounds.getWidth() <= buttonSize ? bounds
            : bounds.translated(span[0] * buttonSize, 0).withWidth((span[1] - span[0] + 1) * buttonSize);
    const auto anchor = JustifiedTextPresentation::baseline(source, 0, true, juce::Rectangle<int>());
    const int left = index == 0 ? 0 : (frame.callouts[index - 1].getRight() + bounds.getX()) / 2;
    const int right = index + 1 == frame.callouts.size() ? availableWidth
            : (bounds.getRight() + frame.callouts[index + 1].getX()) / 2;
    return { anchor, { left, 0, juce::jmax(0, right - left), juce::jmax(0, bounds.getY()) } };
}

const std::array<Button, 4>& presetButtons() {
    static const std::array<Button, 4> result {{
        { { 2, 3 }, "Save current preset", "" }, { { 8, 5 }, "Presets", "" },
        { { 2, 8 }, "Previous Preset", "|<" }, { { 3, 8 }, "Next Preset", ">|" }
    }};
    return result;
}

const std::array<Button, 4>& toolButtons() {
    static const std::array<Button, 4> result {{
        { { 0, 6 }, "Default selector", "4" }, { { 1, 6 }, "Pencil", "5" },
        { { 2, 6 }, "Axe", "6" }, { { 9, 0 }, "Phase Nudge", "" }
    }};
    return result;
}

const std::array<Button, 3>& transportButtons() {
    static const std::array<Button, 3> result {{
        { { 0, 0 }, "Play", "space" }, { { 1, 0 }, "Rewind", "home" },
        { { 2, 0 }, "To end", "end" }
    }};
    return result;
}

const Button& pauseButton() {
    static const Button result { { 3, 0 }, "Pause", "space" };
    return result;
}

juce::Point<int> toolTriggerCell() {
    return { 1, 7 };
}

std::array<int, 2> captionSpan(Cluster cluster) {
    static constexpr std::array<std::array<int, 2>, 4> spans {{ { 0, 2 }, { 0, 3 }, { 0, 2 }, { 0, 1 } }};
    return spans[static_cast<std::size_t>(cluster)];
}

}
