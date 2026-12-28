#include <array>
#include <iterator>
#include <optional>

#include <catch2/catch_test_macros.hpp>

#include <UI/Layout/DraggerGesture.h>

#include "../../UI/Layout/CycleLayout.h"

namespace {

using CycleLayout::Dragger;
using CycleLayout::Evaluation;
using CycleLayout::Pair;
using CycleLayout::Ratios;
using CycleLayout::Rect;
using CycleLayout::State;
using RectValues = std::array<int, 4>;

struct SplitterCase {
    Dragger id;
    Pair pair;
    float Ratios::* ratio;
    bool sideBySide;
    int height;
    std::size_t pairs;
};

constexpr SplitterCase splitters[] {
    { Dragger::cv_wholeDragger, Pair::cv_whole, &Ratios::cv_wholePortion, true, 723, 18 },
    { Dragger::cv_middleDragger, Pair::cv_right, &Ratios::cv_middlePortion, false, 723, 11 },
    { Dragger::cv_envSpectDragger, Pair::cv_leftTriple, &Ratios::cv_surfEnvPortion, false, 723, 5 },
    { Dragger::cv_spectSurfDragger, Pair::cv_spectSurf, &Ratios::cv_spectSurfPortion, false, 723, 3 },
    { Dragger::xv_wholeDragger, Pair::xv_topPair, &Ratios::xv_wholePortion, true, 1016, 20 },
    { Dragger::xv_topBotDragger, Pair::xv_whole, &Ratios::xv_topBttmPortion, false, 1016, 26 },
    { Dragger::xv_spectSurfDragger, Pair::xv_spectSurf, &Ratios::xv_spectSurfPortion, false, 1016, 3 },
    { Dragger::xv_envDfmImpDragger, Pair::xv_envDfmImp, &Ratios::xv_envDfmImpPortion, true, 1016, 5 },
    { Dragger::xv_dfmImpDragger, Pair::xv_dfrm_imp, &Ratios::xv_dfrmImpPortion, true, 1016, 3 }
};

RectValues values(const Rect& bounds) {
    return { bounds.x, bounds.y, bounds.width, bounds.height };
}

const Rect& regionBounds(const Evaluation& layout, CycleLayout::Region region) {
    const auto* leaf = std::get_if<CycleLayout::Leaf>(&region);
    const auto& bounds = leaf != nullptr ? layout.leaves[static_cast<std::size_t>(*leaf)]
                                       : layout.pairs[static_cast<std::size_t>(std::get<Pair>(region))];
    REQUIRE(bounds.has_value());
    return *bounds;
}

template<std::size_t count>
void requirePlacements(
        const std::array<std::optional<Rect>, count>& actual,
        const std::array<std::optional<Rect>, count>& expected) {
    for (std::size_t index = 0; index < count; ++index) {
        CAPTURE(index);
        REQUIRE(actual[index].has_value() == expected[index].has_value());
        if (expected[index]) {
            REQUIRE(values(*actual[index]) == values(*expected[index]));
        }
    }
}

void requireLayout(const Evaluation& actual, const Evaluation& expected) {
    REQUIRE(actual.frame.view == expected.frame.view);
    REQUIRE(actual.frame.root == expected.frame.root);
    REQUIRE(values(actual.frame.bounds) == values(expected.frame.bounds));
    requirePlacements(actual.leaves, expected.leaves);
    requirePlacements(actual.pairs, expected.pairs);
    requirePlacements(actual.draggers, expected.draggers);
}

std::size_t affectedPairs(const SplitterCase& splitter, const State& state) {
    std::size_t count = splitter.pairs;
    if (splitter.pair == Pair::cv_whole || splitter.pair == Pair::cv_right) {
        count += state.bottom == CycleLayout::Bottom::Effects ? 6 : 0;
        count += state.top == CycleLayout::Top::GuideCurves ? 1 : 0;
    }
    return count;
}

void requireHitBounds(const Evaluation& layout, const SplitterCase& splitter, const State& state) {
    const auto split = CycleLayout::specification(splitter.pair, state);
    const auto& parent = regionBounds(layout, splitter.pair);
    const auto& first = regionBounds(layout, split.first);
    const auto& grip = layout.draggers[static_cast<std::size_t>(splitter.id)];
    REQUIRE(grip.has_value());
    if (splitter.sideBySide) {
        REQUIRE(values(*grip) == RectValues {
                parent.x + first.width, parent.y - 2, split.border + 2, parent.height + 4 });
    } else {
        REQUIRE(values(*grip) == RectValues {
                parent.x - 2, parent.y + first.height, parent.width + 4, split.border });
    }
}

}

TEST_CASE("Cycle splitter metadata preserves every original pair ratio member and orientation",
          "[cycle][layout][splitter][metadata]") {
    REQUIRE(std::size(splitters) == CycleLayout::draggerCount);
    for (const auto& splitter : splitters) {
        CAPTURE(static_cast<int>(splitter.id));
        const auto binding = CycleLayout::draggerBinding(splitter.id);
        REQUIRE(binding.pair == splitter.pair);
        REQUIRE(binding.ratio == splitter.ratio);
        State state;
        state.ratios.*binding.ratio = -0.375f;
        const auto split = CycleLayout::specification(binding.pair, state);
        REQUIRE(split.dragger == splitter.id);
        REQUIRE(split.sideBySide == splitter.sideBySide);
        REQUIRE(split.portion == -0.375f);
    }
}

TEST_CASE("Cycle splitter updates reuse placement only inside the affected active subtree",
          "[cycle][layout][splitter][gesture][complexity]") {
    const State selections[] {
        {},
        { {}, CycleLayout::Bottom::Effects, CycleLayout::Top::GuideCurves, CycleLayout::Envelope::ThreeD }
    };
    for (const auto& selection : selections) {
        for (const auto& splitter : splitters) {
            CAPTURE(static_cast<int>(splitter.id), static_cast<int>(selection.bottom));
            State state = selection;
            auto layout = CycleLayout::evaluate(1920, splitter.height, state);
            const auto split = CycleLayout::specification(splitter.pair, state);
            const auto& first = regionBounds(layout, split.first);
            const auto& second = regionBounds(layout, split.second);
            const int firstExtent = splitter.sideBySide ? first.width : first.height;
            const int secondExtent = splitter.sideBySide ? second.width : second.height;
            const int total = firstExtent + secondExtent;
            REQUIRE(total > 0);
            const auto parentBounds = values(regionBounds(layout, splitter.pair));
            const auto initialPairs = layout.visitedPairs;
            const auto initialLeaves = layout.visitedLeaves;
            const auto count = affectedPairs(splitter, state);
            DraggerGesture gesture;
            gesture.begin(firstExtent, secondExtent);

            std::size_t updates = 0;
            for (int delta : { -37, 61, -2 * total, 2 * total }) {
                CAPTURE(delta);
                state.ratios.*splitter.ratio = gesture.portion(delta);
                REQUIRE(state.ratios.*splitter.ratio == float(firstExtent + delta) / float(total));
                CycleLayout::reevaluateSubtree(layout, splitter.pair, state);
                ++updates;
                requireLayout(layout, CycleLayout::evaluate(1920, splitter.height, state));
                requireHitBounds(layout, splitter, state);
                REQUIRE(values(regionBounds(layout, splitter.pair)) == parentBounds);
                REQUIRE(layout.visitedPairs == initialPairs + updates * count);
                REQUIRE(layout.visitedLeaves == initialLeaves + updates * (count + 1));
            }
            REQUIRE(state.ratios.*splitter.ratio > 1.f);
        }
    }
}

TEST_CASE("Cycle subtree evaluation leaves inactive compositions and zero-width evaluations untouched",
          "[cycle][layout][splitter][inactive]") {
    State state;
    state.ratios.cv_wholePortion = -1.5f;
    state.ratios.xv_wholePortion = 2.5f;
    for (int width : { 0, 1920 }) {
        auto layout = CycleLayout::evaluate(width, 1016);
        const auto before = CycleLayout::evaluate(width, 1016);
        CycleLayout::reevaluateSubtree(layout, Pair::cv_whole, state);
        requireLayout(layout, before);
        REQUIRE(layout.visitedPairs == before.visitedPairs);
        REQUIRE(layout.visitedLeaves == before.visitedLeaves);
        if (width == 0) {
            CycleLayout::reevaluateSubtree(layout, Pair::xv_topPair, state);
            requireLayout(layout, before);
            REQUIRE(layout.visitedPairs == 0);
            REQUIRE(layout.visitedLeaves == 0);
        }
    }
}
