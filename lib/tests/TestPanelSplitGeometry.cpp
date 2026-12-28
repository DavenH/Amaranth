#include <array>

#include <catch2/catch_test_macros.hpp>

#include "UI/Layout/PanelPair.h"
#include "UI/Layout/PanelSplitGeometry.h"

namespace {

using PanelSplitGeometry::Constraints;
using PanelSplitGeometry::Rect;
using RectValues = std::array<int, 4>;

struct ReferenceLayout {
    RectValues first;
    RectValues second;
    RectValues dragger;
};

// Independent pre-extraction PanelPair::setBounds oracle: keep both original branches.
ReferenceLayout originalPanelPairBounds(
        int x, int y, int width, int height,
        bool sideBySide, float portion, int border,
        const Constraints& constraints) {
    if (sideBySide) {
        int firstWidth = juce::roundToInt((width - border) * portion);
        int secondWidth = juce::roundToInt((width - border) * (1 - portion));

        if (constraints.minFirst > firstWidth) {
            firstWidth = constraints.minFirst;
            secondWidth = (width - border) - firstWidth;
        } else if (constraints.minSecond > secondWidth) {
            secondWidth = constraints.minSecond;
            firstWidth = (width - border) - secondWidth;
        }

        if (constraints.maxFirst < firstWidth) {
            firstWidth = constraints.maxFirst;
            secondWidth = (width - border) - firstWidth;
        } else if (constraints.maxSecond < secondWidth) {
            secondWidth = constraints.maxSecond;
            firstWidth = (width - border) - secondWidth;
        }

        return {
            { x, y, firstWidth, height },
            { x + firstWidth + border, y, secondWidth, height },
            { x + firstWidth, y - 2, border + 2, height + 4 }
        };
    }

    int firstHeight = juce::roundToInt((height - border) * portion);
    int secondHeight = juce::roundToInt((height - border) * (1 - portion));

    if (constraints.minFirst > firstHeight) {
        firstHeight = constraints.minFirst;
        secondHeight = (height - border) - firstHeight;
    } else if (constraints.minSecond > secondHeight) {
        secondHeight = constraints.minSecond;
        firstHeight = (height - border) - secondHeight;
    }

    if (constraints.maxFirst < firstHeight) {
        firstHeight = constraints.maxFirst;
        secondHeight = (height - border) - firstHeight;
    } else if (constraints.maxSecond < secondHeight) {
        secondHeight = constraints.maxSecond;
        firstHeight = (height - border) - secondHeight;
    }

    return {
        { x, y, width, firstHeight },
        { x, y + firstHeight + border, width, secondHeight },
        { x - 2, y + firstHeight, width + 4, border }
    };
}

RectValues values(const Rect& rect) {
    return { rect.x, rect.y, rect.width, rect.height };
}

RectValues values(Bounded& bounded) {
    return { bounded.getX(), bounded.getY(), bounded.getWidth(), bounded.getHeight() };
}

class RecordingBounded : public Bounded {
public:
    void setBounds(int x, int y, int width, int height) override {
        received = { x, y, width, height };
    }

    juce::Rectangle<int> getBounds() const override {
        return { received[0], received[1], received[2], received[3] };
    }

    int getX() override { return received[0]; }
    int getY() override { return received[1]; }
    int getWidth() override { return received[2]; }
    int getHeight() override { return received[3]; }

    RectValues received {};
};

struct LayoutPreset {
    const char* name;
    float portion;
    int border;
    Constraints constraints;
};

// Distinct fixed-control, collapsed, extended and FX splits from Cycle 1 MainPanel.
constexpr LayoutPreset presets[] {
    { "default",             0.5f,  6, {} },
    { "wave2Dpair",          0.01f, 1, { 5, 5 } },
    { "spectpair",           0.06f, 1, { 64, 64 } },
    { "guidepair",           0.03f, 1, { 64, 64 } },
    { "waveshaper",          0.03f, 1, { 36, 36 } },
    { "cv_keymod",           0.4f,  6, { 60, INT_MAX, 80, 82 } },
    { "cv_bnroscctrls",      0.85f, 6, { 0, INT_MAX, 90, 105 } },
    { "cv_rttb_pair",        0.35f, 6, { 250, 340 } },
    { "cv_menuCons",         0.4f,  6, { 260, 300, 200 } },
    { "cv_menuGen",          0.14f, 6, { 24, 25 } },
    { "cv_middlepair",       0.98f, 2, { 0, INT_MAX, 22, 22 } },
    { "cv_rtb_pair",         0.22f, 6, { 200, 250 } },
    { "cv_rt_pair",          0.3f,  6, { 200, 220 } },
    { "cv_right",            0.6f,  6, { 400, INT_MAX, 240 } },
    { "cv_f3dSurf",          0.5f,  9, { 190, INT_MAX, 190 } },
    { "cv_leftTriple",       0.75f, 9, { 360, INT_MAX, 150 } },
    { "playbackLeft",        0.02f, 6, { 24, INT_MAX, 28 } },
    { "cv_whole",            0.36f, 9, { 250, 800, 650 } },
    { "xv_dfrm_imp",         0.45f, 7, {} },
    { "xv_brws_dfm_imp",     0.4f,  7, {} },
    { "xv_trtrbr_pair",      0.85f, 6, { 0, INT_MAX, 100, 105 } },
    { "xv_trtrb_pair",        0.4f,  6, { 210, 370 } },
    { "xv_trtr_pair",        0.14f, 6, { 24, 25, 110 } },
    { "xv_trbr_pair",         0.5f,  7, {} },
    { "xv_trbl_pair",        0.47f, 6, {} },
    { "xv_trt_pair",          0.2f,  6, { 180, 220 } },
    { "xv_trb_pair",         0.75f, 6, { 0, INT_MAX, 255, 450 } },
    { "xv_tr_pair",          0.25f, 6, { 180, 300 } },
    { "xv_top_pair",          0.3f,  9, { 360, 720 } },
    { "xv_whole",            0.84f, 9, { 0, INT_MAX, 165, 350 } },
    { "ev_tubeparamfx",       0.3f,  6, { 104, 124 } }
};

void requirePairLayout(
        PanelPair& pair,
        const RecordingBounded& first,
        const RecordingBounded& second,
        const Rect& bounds,
        const Constraints& constraints) {
    const auto layout = PanelSplitGeometry::splitBounds(
            bounds, pair.sideBySide, pair.getPortion(), pair.getBorder(), constraints);

    REQUIRE(values(pair) == values(bounds));
    REQUIRE(first.received == values(layout.first));
    REQUIRE(second.received == values(layout.second));
}

}

TEST_CASE("Panel split geometry and PanelPair retain original Cycle 1 layout presets", "[layout][panel-split]") {
    constexpr std::array<int, 2> dimensions[] {
        { -37, 19 }, { -1, -3 }, { 0, 0 }, { 1, 1 }, { 2, 3 }, { 5, 4 },
        { 6, 6 }, { 7, 9 }, { 9, 7 }, { 21, 22 }, { 24, 25 }, { 63, 64 },
        { 65, 127 }, { 190, 191 }, { 250, 340 }, { 399, 400 }, { 650, 240 },
        { 800, 720 }, { 1023, 511 }, { 1100, 700 }, { 1280, 800 }, { 1920, 1080 },
        { 2560, 1440 }, { 3840, 2160 }, { 65535, 1'000'001 }, { 16'777'217, 33'554'431 }
    };
    constexpr std::array<int, 2> origins[] { { 0, 0 }, { 17, 31 }, { -113, -47 } };

    for (const bool sideBySide : { false, true }) {
        for (const auto& preset : presets) {
            RecordingBounded first;
            RecordingBounded second;
            const auto& limits = preset.constraints;
            PanelPair pair(nullptr, &first, &second, sideBySide, preset.portion, preset.name,
                           preset.border, limits.minFirst, limits.maxFirst, limits.minSecond, limits.maxSecond);

            for (const auto& size : dimensions) {
                for (const auto& origin : origins) {
                    CAPTURE(sideBySide, preset.name, size[0], size[1], origin[0], origin[1]);
                    const Rect bounds { origin[0], origin[1], size[0], size[1] };
                    const auto expected = originalPanelPairBounds(
                            bounds.x, bounds.y, bounds.width, bounds.height,
                            sideBySide, preset.portion, preset.border, limits);
                    const auto layout = PanelSplitGeometry::splitBounds(
                            bounds, sideBySide, preset.portion, preset.border, limits);
                    const auto sizes = PanelSplitGeometry::splitAxis(
                            sideBySide ? bounds.width : bounds.height, preset.portion, preset.border, limits);

                    REQUIRE(values(layout.first) == expected.first);
                    REQUIRE(values(layout.second) == expected.second);
                    REQUIRE(values(layout.dragger) == expected.dragger);
                    REQUIRE(sizes.first == expected.first[sideBySide ? 2 : 3]);
                    REQUIRE(sizes.second == expected.second[sideBySide ? 2 : 3]);

                    pair.setBounds(bounds.x, bounds.y, bounds.width, bounds.height);
                    requirePairLayout(pair, first, second, bounds, limits);
                }
            }
        }
    }
}

TEST_CASE("Panel split axes match original rounding across portions and conflicting constraints", "[layout][panel-split]") {
    constexpr float portions[] { -0.25f, 0.f, 0.01f, 0.03f, 0.06f, 0.35f, 0.47f, 0.5f, 0.75f, 0.98f, 1.f, 1.25f };
    constexpr int borders[] { -3, 0, 1, 2, 6, 7, 9, 20 };
    constexpr Constraints constraints[] {
        {},
        { 80, INT_MAX, 80, INT_MAX },
        { 0, 20, 0, 20 },
        { 80, 20, 90, 10 },
        { -40, -3, -30, -1 },
        { 0, 0, 0, 0 },
        { 64, 64, 22, 22 }
    };

    for (int length = -12; length <= 128; ++length) {
        for (const float portion : portions) {
            for (const int border : borders) {
                for (const auto& limits : constraints) {
                    CAPTURE(length, portion, border, limits.minFirst, limits.maxFirst, limits.minSecond, limits.maxSecond);
                    const auto expected = originalPanelPairBounds(0, 0, length, 13, true, portion, border, limits);
                    const auto sizes = PanelSplitGeometry::splitAxis(length, portion, border, limits);
                    const std::array<int, 2> actual { sizes.first, sizes.second };
                    const std::array<int, 2> reference { expected.first[2], expected.second[2] };

                    REQUIRE(actual == reference);
                }
            }
        }
    }
}

TEST_CASE("Panel split keeps independent rounding discrepancies", "[layout][panel-split]") {
    for (const int length : { 1, 3 }) {
        CAPTURE(length);
        const auto sizes = PanelSplitGeometry::splitAxis(length, 0.5f, 0);
        const int independentlyRounded = juce::roundToInt(length * 0.5f);
        const int discrepancy = sizes.first + sizes.second - length;

        REQUIRE(sizes.first == independentlyRounded);
        REQUIRE(sizes.second == independentlyRounded);
        REQUIRE((discrepancy == -1 || discrepancy == 1));
    }
}

TEST_CASE("Panel split preserves first-clamp precedence without repairing conflicting limits", "[layout][panel-split]") {
    struct ClampCase {
        Constraints constraints;
        int first;
        int second;
    };
    constexpr ClampCase cases[] {
        { { 80, INT_MAX, 80, INT_MAX }, 80, 20 },
        { { 0, INT_MAX, 80, INT_MAX }, 20, 80 },
        { { 0, 20, 0, 20 }, 20, 80 },
        { { 0, INT_MAX, 0, 20 }, 80, 20 },
        { { 80, 30, 90, 10 }, 30, 70 },
        { { 80, INT_MAX, 0, 10 }, 90, 10 },
        { { 80, 90, 0, 10 }, 90, 10 },
        { { 0, 0, 0, 0 }, 0, 100 }
    };

    for (const auto& test : cases) {
        CAPTURE(test.constraints.minFirst, test.constraints.maxFirst, test.constraints.minSecond, test.constraints.maxSecond);
        const auto sizes = PanelSplitGeometry::splitAxis(100, 0.5f, 0, test.constraints);

        REQUIRE(sizes.first == test.first);
        REQUIRE(sizes.second == test.second);
    }
}

TEST_CASE("Panel split rectangles preserve offsets and orientation-specific dragger overscan", "[layout][panel-split]") {
    const Rect bounds { 17, 31, 110, 54 };
    const auto horizontal = PanelSplitGeometry::splitBounds(bounds, true, 0.25f, 6);
    const auto vertical = PanelSplitGeometry::splitBounds(bounds, false, 0.25f, 6);

    REQUIRE(values(horizontal.first) == RectValues { 17, 31, 26, 54 });
    REQUIRE(values(horizontal.second) == RectValues { 49, 31, 78, 54 });
    REQUIRE(values(horizontal.dragger) == RectValues { 43, 29, 8, 58 });
    REQUIRE(values(vertical.first) == RectValues { 17, 31, 110, 12 });
    REQUIRE(values(vertical.second) == RectValues { 17, 49, 110, 36 });
    REQUIRE(values(vertical.dragger) == RectValues { 15, 43, 114, 6 });

    const Rect crampedBounds { -3, -9, -5, -7 };
    const auto crampedHorizontal = PanelSplitGeometry::splitBounds(crampedBounds, true, 0.5f, 6, { 64, 64 });
    const auto crampedVertical = PanelSplitGeometry::splitBounds(crampedBounds, false, 0.5f, 6, { 64, 64 });

    REQUIRE(values(crampedHorizontal.first) == RectValues { -3, -9, 64, -7 });
    REQUIRE(values(crampedHorizontal.second) == RectValues { 67, -9, -75, -7 });
    REQUIRE(values(crampedHorizontal.dragger) == RectValues { 61, -11, 8, -3 });
    REQUIRE(values(crampedVertical.first) == RectValues { -3, -9, -5, 64 });
    REQUIRE(values(crampedVertical.second) == RectValues { -3, 61, -5, -77 });
    REQUIRE(values(crampedVertical.dragger) == RectValues { -5, 55, -1, 6 });
}

TEST_CASE("PanelPair delegates relayout using current portion and axis-specific constraints", "[layout][panel-split]") {
    for (const bool sideBySide : { false, true }) {
        RecordingBounded first;
        RecordingBounded second;
        PanelPair pair(nullptr, &first, &second, sideBySide, 0.35f, "relayout");
        pair.setMinWidth(100, 30);
        pair.setMaxWidth(120, 70);
        pair.setMinHeight(40, 80);
        pair.setMaxHeight(60, 110);
        const Constraints widthLimits { 100, 120, 30, 70 };
        const Constraints heightLimits { 40, 60, 80, 110 };
        const auto& limits = sideBySide ? widthLimits : heightLimits;
        const Rect bounds { -17, 23, 301, 207 };

        pair.setBounds(bounds.x, bounds.y, bounds.width, bounds.height);
        requirePairLayout(pair, first, second, bounds, limits);

        for (const float portion : { -0.25f, 0.f, 0.47f, 0.98f, 1.f, 1.25f }) {
            CAPTURE(sideBySide, portion);
            pair.setPortion(portion);
            pair.resized();
            requirePairLayout(pair, first, second, bounds, limits);
        }

        pair.sideBySide = !sideBySide;
        pair.resized();
        requirePairLayout(pair, first, second, bounds, sideBySide ? heightLimits : widthLimits);

        pair.setExactWidth(64, 22);
        pair.setExactHeight(24, 82);
        const Rect crampedBounds { 31, -41, 3, 5 };
        pair.setBounds(crampedBounds.x, crampedBounds.y, crampedBounds.width, crampedBounds.height);
        requirePairLayout(pair, first, second, crampedBounds,
                          pair.sideBySide ? Constraints { 64, 64, 22, 22 } : Constraints { 24, 24, 82, 82 });
    }
}
