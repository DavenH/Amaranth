#include "WorkspacePresentation.h"

namespace WorkspacePresentation {
namespace {

juce::Rectangle<float> outlineBounds(const PanelSplitGeometry::Rect& bounds) noexcept {
    // Keep integer border arithmetic before conversion, as in MainPanel's original paint.
    const int x = bounds.x - CycleLayout::mBord / 3;
    const int y = bounds.y - CycleLayout::mBord / 3;
    const int width = bounds.width + 2 * CycleLayout::mBord / 3 - 1;
    const int height = bounds.height + 2 * CycleLayout::mBord / 3 - 1;
    return { float(x), float(y), float(width), float(height) };
}

FocusDecoration focusDecoration(const PanelSplitGeometry::Rect& bounds) noexcept {
    const auto expanded = outlineBounds(bounds);
    return {
        { int(expanded.getX()), int(expanded.getY()), int(expanded.getWidth()), int(expanded.getHeight()) },
        juce::Colour(0.6f, 0.3f, 0.65f, 1.f),
        2
    };
}

}

const std::array<CycleLayout::Region, 21>& outlinedRegions() noexcept {
    using CycleLayout::Leaf;
    using CycleLayout::Pair;

    static constexpr std::array<CycleLayout::Region, 21> regions {{
        Pair::wavePair, Pair::envPair, Pair::spectPair,
        Leaf::keybBounds, Leaf::consBounds, Leaf::genBounds, Leaf::propsBounds, Leaf::modBounds,
        Leaf::bnrBounds, Leaf::oscCtrlBounds, Leaf::playbackBounds, Leaf::menuBounds,
        Pair::wave2DPair, Pair::guideCurvePair, Pair::wshpPair, Pair::irmodPair,
        Leaf::unisonBounds, Leaf::delayBounds, Leaf::reverbBounds, Leaf::eqBounds, Leaf::spectrum2D
    }};
    return regions;
}

Frame frame(const std::vector<PanelSplitGeometry::Rect>& regions, std::optional<PanelSplitGeometry::Rect> focus) {
    Frame result;
    result.strokes.reserve(regions.size() * 3);

    for (const auto& region : regions) {
        if (region.width == 0) {
            continue;
        }

        const auto bounds = outlineBounds(region);
        const float x = bounds.getX();
        const float y = bounds.getY();
        const float w = bounds.getWidth();
        const float h = bounds.getHeight();

        result.strokes.push_back({ { x + 1.5f, y + 1.5f, w - 2, h - 2 }, juce::Colours::black });
        result.strokes.push_back({ { x + 0.f, y + 0.f, w + 1.f, h + 1.f }, juce::Colour::greyLevel(0.2f) });
        result.strokes.push_back({ { x - 1, y - 1, w + 3, h + 3 }, juce::Colour::greyLevel(0.1f) });
    }

    if (focus) {
        result.focus = focusDecoration(*focus);
    }

    return result;
}

}
