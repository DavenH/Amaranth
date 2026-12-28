#include <optional>

#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/SelectorInput.h>

#include "JuceHeader.h"

namespace {

// Frozen SelectorPanel input from 300267c1, before shared extraction. This oracle
// deliberately calls no shared selector operation.
struct OriginalSelector {
    int current;
    int count;
    int dragged {};
    float wheelAccum {};
    int publications {};

    void preview(int offset) {
        dragged = offset;
        if (current + dragged > count - 1) {
            dragged = count - 1 - current;
        }
        if (current + dragged < 0) {
            dragged = -current;
        }
    }

    void drag(int distanceY) { preview(-(distanceY * count) / 60); }

    void release() {
        if (dragged == 0) {
            return;
        }
        current += dragged;
        current = juce::jlimit(0, count - 1, current);
        dragged = 0;
        ++publications;
    }

    void wheel(float deltaY, bool inertial, float threshold) {
        if (inertial || juce::approximatelyEqual(deltaY, 0.0f)) {
            return;
        }
        if ((wheelAccum > 0.f && deltaY < 0.f) || (wheelAccum < 0.f && deltaY > 0.f)) {
            wheelAccum = 0.f;
        }
        wheelAccum += deltaY;
        if (wheelAccum < threshold && wheelAccum > -threshold) {
            return;
        }
        const int direction = wheelAccum > 0.f ? 1 : -1;
        wheelAccum -= direction * threshold;
        preview(direction);
        release();
    }
};

}

TEST_CASE("Shared selector retains original preview release and accumulated wheel sequences",
          "[selector][input][original-oracle]") {
    for (int count : { 1, 3, 20, 10000 }) {
        for (float threshold : { 0.2f, 0.42f }) {
            OriginalSelector original { count / 2, count };
            SelectorInput::State state;
            int current = original.current;
            int publications = 0;
            const auto compare = [&] {
                REQUIRE(current == original.current);
                REQUIRE(state.indexDragged == original.dragged);
                REQUIRE(state.wheelDeltaAccum == original.wheelAccum);
                REQUIRE(publications == original.publications);
            };
            const auto commit = [&] {
                original.release();
                const auto selected = SelectorInput::release(state, current, count);
                if (selected.has_value()) {
                    current = *selected;
                    ++publications;
                }
                compare();
            };
            for (int distance : { 1, -9, -19, 60, -120, 0 }) {
                const int committed = current;
                original.drag(distance);
                SelectorInput::drag(state, current, count, distance);
                compare();
                REQUIRE(current == committed);
                commit();
            }
            struct Wheel { float delta; bool inertial; };
            const Wheel wheels[] {
                { 0.f, false }, { 1.f, true }, { 50.f / 256.f, false },
                { 50.f / 256.f, false }, { 50.f / 256.f, false },
                { -0.1f, false }, { -0.1f, false }, { -0.3f, false },
                { 1.5f, false }, { 0.01f, false }, { 0.01f, false },
                { -1.5f, false }, { -0.01f, false }, { -0.01f, false }
            };
            for (const auto& wheel : wheels) {
                original.wheel(wheel.delta, wheel.inertial, threshold);
                const auto selected = SelectorInput::wheel(state, current, count, wheel.delta, wheel.inertial, threshold);
                if (selected.has_value()) {
                    current = *selected;
                    ++publications;
                }
                compare();
            }
        }
    }
}

TEST_CASE("Layer wheel selection consumes one threshold and small previews remain uncommitted",
          "[selector][input][layer-sequence]") {
    SelectorInput::State state;
    int current = 2;
    for (int notch = 0; notch < 2; ++notch) {
        REQUIRE_FALSE(SelectorInput::wheel(state, current, 8, 50.f / 256.f, false, 0.42f).has_value());
    }
    REQUIRE(SelectorInput::wheel(state, current, 8, 50.f / 256.f, false, 0.42f) == 3);
    state = {};
    REQUIRE(SelectorInput::wheel(state, current, 8, 1.5f, false, 0.42f) == 3);
    REQUIRE(state.wheelDeltaAccum == 1.5f - 0.42f);
    SelectorInput::drag(state, current, 8, -7);
    REQUIRE(state.indexDragged == 0);
    REQUIRE_FALSE(SelectorInput::release(state, current, 8).has_value());
    SelectorInput::drag(state, current, 8, -8);
    REQUIRE(state.indexDragged == 1);
    REQUIRE(current == 2);
    REQUIRE(SelectorInput::release(state, current, 8) == 3);
    REQUIRE(state.indexDragged == 0);
}
