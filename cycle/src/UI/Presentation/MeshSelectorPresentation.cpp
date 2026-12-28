#include "MeshSelectorPresentation.h"

namespace MeshSelectorPresentation {

Metrics metrics() {
    return {};
}

std::vector<Command> commands(bool doubleApplicable, bool pasteApplicable) {
    std::vector<Command> result {
        { 100, "Save as...", "save", true }, { 102, "Copy", "copy", true },
        { 103, "Paste", "paste", pasteApplicable }
    };
    if (doubleApplicable) {
        result.push_back({ 104, "Double", "double", true });
    }
    return result;
}

SaveFrame saveFrame(int width, int height) {
    SaveFrame result;
    juce::Rectangle<int> bounds { 0, 0, width, height };
    bounds.reduce(2, 8);
    result.saveButton = bounds.removeFromRight(50);
    result.saveButton.removeFromTop(8);
    bounds.removeFromRight(4);
    auto name = bounds.removeFromRight(bounds.getWidth() / 2);
    result.nameLabel = name.removeFromTop(8);
    name.removeFromTop(2);
    result.nameEditor = name;
    bounds.removeFromRight(4);
    result.folderLabel = bounds.removeFromTop(8);
    bounds.removeFromTop(2);
    result.folderEditor = bounds;
    return result;
}

SaveStyle saveStyle() {
    return {};
}

juce::Path saveOutline(int width, int height, juce::Point<float> target) {
    const auto style = saveStyle();
    const juce::Rectangle<float> bounds { 0, 0, float(width), float(height) };
    const auto content = bounds.reduced(float(style.border));
    juce::Path outline;
    outline.addBubble(content.expanded(style.bodyGap), bounds, target, style.cornerSize, style.arrowWidth);
    return outline;
}

Row row(int width, int height, bool hovered) {
    Row result;
    result.hovered = hovered;
    result.bounds = { 0, 0, width, height };
    result.text = { 30, 0, 3 * width / 4, height };
    result.fill = juce::Colours::black.withAlpha(0.7f);
    result.ink = juce::Colour::greyLevel(hovered ? 0.8f : 0.65f);
    return result;
}

void paintRow(juce::Graphics& graphics, const Row& frame, const juce::String& name) {
    if (frame.hovered) {
        graphics.fillAll(frame.fill);
    }
    graphics.setColour(frame.ink);
    graphics.setFont(frame.fontHeight);
    graphics.drawText(name, frame.text, juce::Justification::centredLeft, true);
}

}
