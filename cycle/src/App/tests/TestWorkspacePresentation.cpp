#include <algorithm>
#include <array>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "../../UI/Presentation/WorkspacePresentation.h"

namespace {

using CycleLayout::Bottom;
using CycleLayout::Envelope;
using CycleLayout::Leaf;
using CycleLayout::Pair;
using CycleLayout::Region;
using CycleLayout::State;
using CycleLayout::Top;
using PanelSplitGeometry::Rect;

struct OriginalStroke {
    std::array<float, 4> bounds;
    juce::Colour colour;
};

// Frozen MainPanel::paint recipe: do not derive this oracle from the new presenter.
// NOLINTBEGIN(bugprone-integer-division)
std::vector<OriginalStroke> originalStrokes(const std::vector<Rect>& regions) {
    constexpr int mBord = 6;
    std::vector<OriginalStroke> result;

    for (const auto& region : regions) {
        if (region.width == 0) {
            continue;
        }

        auto x = float(region.x - mBord / 3);
        auto y = float(region.y - mBord / 3);
        auto w = float(region.width + 2 * mBord / 3 - 1);
        auto h = float(region.height + 2 * mBord / 3 - 1);

        result.push_back({ { x + 1.5f, y + 1.5f, w - 2, h - 2 }, juce::Colours::black });
        result.push_back({ { x + 0.f, y + 0.f, w + 1.f, h + 1.f }, juce::Colour::greyLevel(0.2f) });
        result.push_back({ { x - 1, y - 1, w + 3, h + 3 }, juce::Colour::greyLevel(0.1f) });
    }

    return result;
}

juce::Rectangle<int> originalFocusBounds(const Rect& region) {
    constexpr int mBord = 6;
    auto x = float(region.x - mBord / 3);
    auto y = float(region.y - mBord / 3);
    auto w = float(region.width + 2 * mBord / 3 - 1);
    auto h = float(region.height + 2 * mBord / 3 - 1);
    return { int(x), int(y), int(w), int(h) };
}
// NOLINTEND(bugprone-integer-division)

void requireOriginalStrokes(const WorkspacePresentation::Frame& actual, const std::vector<OriginalStroke>& expected) {
    REQUIRE(actual.strokes.size() == expected.size());

    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        const auto& stroke = actual.strokes[index];
        const std::array<float, 4> bounds {
            stroke.bounds.getX(), stroke.bounds.getY(), stroke.bounds.getWidth(), stroke.bounds.getHeight()
        };
        REQUIRE(bounds == expected[index].bounds);
        REQUIRE(stroke.colour == expected[index].colour);
        REQUIRE(stroke.thickness == 1.f);
    }
}

// Independent transcription of MainPanel's old temp array plus the spectrum2D zoom leaf.
constexpr std::array<Region, 21> originalRegions {{
    Pair::wavePair, Pair::envPair, Pair::spectPair,
    Leaf::keybBounds, Leaf::consBounds, Leaf::genBounds, Leaf::propsBounds, Leaf::modBounds,
    Leaf::bnrBounds, Leaf::oscCtrlBounds, Leaf::playbackBounds, Leaf::menuBounds,
    Pair::wave2DPair, Pair::guideCurvePair, Pair::wshpPair, Pair::irmodPair,
    Leaf::unisonBounds, Leaf::delayBounds, Leaf::reverbBounds, Leaf::eqBounds, Leaf::spectrum2D
}};

const std::optional<Rect>& placement(const CycleLayout::Evaluation& layout, const Region& region) {
    if (const auto* leaf = std::get_if<Leaf>(&region)) {
        return layout.leaves[static_cast<std::size_t>(*leaf)];
    }

    return layout.pairs[static_cast<std::size_t>(std::get<Pair>(region))];
}

// These are unvisited original composition branches, not MainPanel's retained toggle-set state.
std::vector<Region> unvisitedRegions(bool unified, const State& state) {
    std::vector<Region> result { Leaf::bnrBounds };
    if (unified) {
        return result;
    }

    if (state.bottom == Bottom::Waveform) {
        const std::array<Region, 6> effects {{
            Pair::wshpPair, Pair::irmodPair, Leaf::unisonBounds,
            Leaf::delayBounds, Leaf::reverbBounds, Leaf::eqBounds
        }};
        result.insert(result.end(), effects.begin(), effects.end());
    } else {
        result.emplace_back(Pair::wave2DPair);
    }

    result.push_back(state.top == Top::Spectrum ? Region { Pair::guideCurvePair } : Region { Leaf::spectrum2D });
    return result;
}

}

TEST_CASE("Workspace strokes match the frozen three-pass recipe for signed and zero source bounds",
          "[cycle][workspace][presentation][geometry]") {
    const int origins[] { -16777219, -7, 0, 37, 16777219 };
    const int extents[] { -101, -1, 0, 1, 2, 107, 16777219 };
    std::vector<Rect> regions;

    for (int x : origins) {
        for (int y : origins) {
            for (int width : extents) {
                for (int height : extents) {
                    regions.push_back({ x, y, width, height });
                }
            }
        }
    }

    const auto frame = WorkspacePresentation::frame(regions);
    requireOriginalStrokes(frame, originalStrokes(regions));
    REQUIRE_FALSE(frame.focus.has_value());
}

TEST_CASE("Workspace focus is explicit and retains the original integer decoration request",
          "[cycle][workspace][presentation][focus]") {
    const Rect cases[] {
        { 0, 0, 0, 0 }, { -7, -11, 0, 61 }, { 17, 29, 101, 0 },
        { -7, 13, -101, -61 }, { 17, -29, 101, 61 },
        { 16777219, -16777219, 16777219, -16777219 }
    };

    for (const auto& bounds : cases) {
        CAPTURE(bounds.x, bounds.y, bounds.width, bounds.height);
        const auto frame = WorkspacePresentation::frame({}, bounds);
        REQUIRE(frame.strokes.empty());
        REQUIRE(frame.focus.has_value());
        REQUIRE(frame.focus->bounds == originalFocusBounds(bounds));
        REQUIRE(frame.focus->colour == juce::Colour(0.6f, 0.3f, 0.65f, 1.f));
        REQUIRE(frame.focus->cornerSize == 2);
    }

    REQUIRE_FALSE(WorkspacePresentation::frame({}).focus.has_value());
}

TEST_CASE("Workspace frames own their geometry after source facts and earlier frames are destroyed",
          "[cycle][workspace][presentation][ownership]") {
    const auto frame = [] {
        const std::vector<Rect> regions { { 19, 31, 80, 60 }, { -13, -17, -1, 0 } };
        const std::optional<Rect> focus { { 19, 31, 80, 60 } };
        auto original = WorkspacePresentation::frame(regions, focus);
        auto copy = original;
        original.strokes.clear();
        original.focus.reset();
        return copy;
    }();

    requireOriginalStrokes(frame, originalStrokes({ { 19, 31, 80, 60 }, { -13, -17, -1, 0 } }));
    REQUIRE(frame.focus.has_value());
    REQUIRE(frame.focus->bounds == originalFocusBounds({ 19, 31, 80, 60 }));
}

TEST_CASE("Workspace registry preserves all original initial outline keys including paired effects and spectrum zoom",
          "[cycle][workspace][presentation][registry]") {
    REQUIRE(WorkspacePresentation::outlinedRegions() == originalRegions);
}

TEST_CASE("Workspace registry maps unified and collapsed active placements without fabricated absent bounds",
          "[cycle][workspace][presentation][layout]") {
    for (int width : { 0, 37, 1920 }) {
        for (int height : { 723, 724, 1016 }) {
            for (auto bottom : { Bottom::Waveform, Bottom::Effects }) {
                for (auto top : { Top::Spectrum, Top::GuideCurves }) {
                    for (auto envelope : { Envelope::TwoD, Envelope::ThreeD }) {
                        CAPTURE(width, height, int(bottom), int(top), int(envelope));
                        const State state { {}, bottom, top, envelope };
                        const auto layout = CycleLayout::evaluate(width, height, state);
                        const auto absent = unvisitedRegions(height >= 724, state);
                        std::vector<Rect> regions;

                        for (const auto& region : WorkspacePresentation::outlinedRegions()) {
                            const auto& bounds = placement(layout, region);
                            const bool active = width != 0
                                    && std::find(absent.begin(), absent.end(), region) == absent.end();
                            REQUIRE(bounds.has_value() == active);
                            if (bounds) {
                                regions.push_back(*bounds);
                            }
                        }

                        const auto frame = WorkspacePresentation::frame(regions);
                        requireOriginalStrokes(frame, originalStrokes(regions));
                        REQUIRE_FALSE(frame.focus.has_value());
                    }
                }
            }
        }
    }
}
