#include <utility>

#include "IconButtonPresentation.h"

namespace IconButtonPresentation {
namespace {

EffectKind selectedEffect(const Input& input) {
    if (!input.applicable) {
        return EffectKind::None;
    }
    if (input.mouseOver && !input.buttonDown) {
        return EffectKind::Hover;
    }
    if (input.buttonDown) {
        return EffectKind::Pressed;
    }
    return input.pendingCount > 0 ? EffectKind::Pending : EffectKind::Shadow;
}

Highlight highlightFor(const Input& input) {
    return { input.applicable && input.highlit, { 0, 0, 24, 24 }, 2.f,
             juce::Colour::greyLevel(0.7f), { 5, 5 }, juce::Colour(70, 84, 98), { 26, 20 }, 0.35f };
}

Power powerFor(const Input& input) {
    auto bounds = juce::Rectangle<int>(0, 0, input.width, input.height).removeFromTop(6).removeFromLeft(6).reduced(2, 2);
    return { input.powered, bounds, juce::Colour::greyLevel(input.highlit ? 0.8f : 0.6f) };
}

}

Effect effectStyle(EffectKind kind) {
    switch (kind) {
        case EffectKind::Shadow:
            return { kind, 2.f, juce::Colours::black, { 2, 1 }, 1.f };
        case EffectKind::Hover:
            return { kind, 2.f, juce::Colours::lightblue.withAlpha(0.5f), {}, 0.5f };
        case EffectKind::Pressed:
            return { kind, 3.f, juce::Colour(240, 180, 0), {}, 0.7f };
        case EffectKind::Pending:
            return { kind, 3.f, juce::Colour(90, 180, 240), {}, 0.7f };
        case EffectKind::None:
            return {};
    }
    return {};
}

Result calculate(const Input& input) {
    const auto effect = effectStyle(selectedEffect(input));
    const Sprite image {
        { (cellSize - input.imageWidth) / 2, (cellSize - input.imageHeight) / 2, input.imageWidth, input.imageHeight },
        input.applicable ? effect.opacity : 0.4f
    };
    return { highlightFor(input), effect, image, powerFor(input) };
}

Outline outline(int width, int height) {
    juce::Path path;
    path.addRoundedRectangle(0, 0, width - 1, height - 1, 4);
    return { std::move(path), { 0.5f, 0.5f }, 1.f, juce::Colours::black };
}

juce::Path outlineFill(const Outline& outline) {
    juce::Path fill;
    juce::PathStrokeType(outline.thickness).createStrokedPath(fill, outline.path,
            juce::AffineTransform::translation(outline.translation.x, outline.translation.y));
    return fill;
}

juce::Rectangle<int> atlasCell(int column, int row) {
    return { column * cellSize, row * cellSize, cellSize, cellSize };
}

}
