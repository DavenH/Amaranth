#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "Inter/Interactor.h"
#include "UI/Panels/Panel.h"
#include "UI/Presentation/ViewportGeometry.h"
#include "Util/NumberUtils.h"

namespace {

using ViewportGeometry::Axis;
using ViewportGeometry::Bounds;
using ViewportGeometry::GridSpec;
using ViewportGeometry::ZoomAnchors;

std::uint32_t bits(float value) {
    std::uint32_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

void requireExact(float actual, float expected) {
    CAPTURE(actual, expected);
    REQUIRE(bits(actual) == bits(expected));
}

void requireZoom(const ZoomRect& actual, const ZoomRect& expected) {
    requireExact(actual.x, expected.x);
    requireExact(actual.y, expected.y);
    requireExact(actual.w, expected.w);
    requireExact(actual.h, expected.h);
    requireExact(actual.xMinimum, expected.xMinimum);
    requireExact(actual.xMaximum, expected.xMaximum);
    requireExact(actual.yMinimum, expected.yMinimum);
    requireExact(actual.yMaximum, expected.yMaximum);
}

ZoomRect rangedZoom(float x, float y, float w, float h, float minimum, float maximum) {
    ZoomRect result(x, y, w, h);
    result.xMinimum = minimum;
    result.xMaximum = maximum;
    result.yMinimum = minimum;
    result.yMaximum = maximum;
    return result;
}

// Independent pre-extraction Panel arithmetic. Do not derive these from core transforms.
struct OriginalViewport {
    Bounds bounds;
    const ZoomRect& rect;

    float sx(float x) const {
        return (x - rect.x) / rect.w *
                (bounds.width - (bounds.paddingLeft + bounds.paddingRight)) + bounds.paddingLeft;
    }

    float sy(float y) const {
        return (1 - rect.y - y) / rect.h *
                (bounds.height - 2 * bounds.verticalPadding) + bounds.verticalPadding;
    }

    float invertX(int x) const {
        return (x - bounds.paddingLeft) / float(bounds.width - (bounds.paddingLeft + bounds.paddingRight)) *
                rect.w + rect.x;
    }

    float invertY(int y) const {
        return 1 - rect.y + rect.h * (y - bounds.verticalPadding) /
                (2 * bounds.verticalPadding - bounds.height);
    }

    float invertXNoZoom(int x) const {
        return x / float(bounds.width);
    }

    float invertYNoZoom(int y) const {
        return (bounds.height - y) / float(bounds.height);
    }
};

struct GridStorage {
    GridStorage() :
            verticalMajor(majorX.data(), 64)
        ,   verticalMinor(minorX.data(), 257)
        ,   horizontalMajor(majorY.data(), 64)
        ,   horizontalMinor(minorY.data(), 256) {
        majorX.fill(sentinel);
        minorX.fill(sentinel);
        majorY.fill(sentinel);
        minorY.fill(sentinel);
    }

    ViewportGeometry::GridBuffers views() {
        return { verticalMajor, verticalMinor, horizontalMajor, horizontalMinor };
    }

    void requireGuards() const {
        REQUIRE(majorX.back() == sentinel);
        REQUIRE(minorX.back() == sentinel);
        REQUIRE(majorY.back() == sentinel);
        REQUIRE(minorY.back() == sentinel);
    }

    static constexpr float sentinel = -12345.f;
    // Match the original VecOps allocation/partition alignment, independently of stack placement.
    alignas(64) std::array<float, 65> majorX;
    alignas(64) std::array<float, 258> minorX;
    alignas(64) std::array<float, 65> majorY;
    alignas(64) std::array<float, 257> minorY;
    Buffer<float> verticalMajor;
    Buffer<float> verticalMinor;
    Buffer<float> horizontalMajor;
    Buffer<float> horizontalMinor;
};

// Original Panel::updateBackground, including endpoint/count asymmetries and Buffer ramps.
void originalGrid(const Bounds& bounds, const ZoomRect& rect, const GridSpec& spec,
                  GridStorage& grid, bool onlyVertical) {
    const int minorLineOrder = 64;
    const int majorLineOrder = 8;
    float zoomLeft = rect.x - spec.paddingLeft;
    float zoomRight = rect.x + rect.w - spec.paddingRight;
    float fineX;
    float coarseX;
    float xScale = rect.xMaximum - spec.paddingLeft - spec.paddingRight;
    float yScale = rect.yMaximum - spec.paddingTop - spec.paddingBottom;

    if (spec.timeRelevant) {
        float timeInc = 1.f / NumberUtils::nextPower2(juce::roundToInt(16 / rect.w));
        coarseX = 4 * timeInc;
        fineX = timeInc;
    } else {
        fineX = xScale / float(minorLineOrder);
        coarseX = xScale / float(majorLineOrder);
    }

    {
        int startIdx = juce::jmax(0, (int) ceilf(zoomLeft / fineX));
        int endIdx = (int) ceilf(zoomRight / fineX);
        float offset = spec.paddingLeft + startIdx * fineX;
        int maxSize = juce::jmin(256, (int) ceilf(xScale / fineX));
        int numLines = juce::jmax(0, juce::jmin(maxSize, endIdx - startIdx) + 1);
        grid.verticalMinor.resize(numLines);
        if (numLines > 0) {
            grid.verticalMinor.ramp(offset, fineX);
        }
    }

    {
        int startIdx = juce::jmax(0, (int) ceilf(zoomLeft / coarseX));
        int endIdx = (int) ceilf(zoomRight / coarseX);
        float offset = spec.paddingLeft + startIdx * coarseX;
        int maxSize = juce::jmin(64, (int) ceilf(xScale / coarseX));
        int numLines = juce::jmax(0, juce::jmin(maxSize, endIdx - startIdx));
        grid.verticalMajor.resize(numLines);
        if (numLines > 0) {
            grid.verticalMajor.ramp(offset, coarseX);
        }
    }

    float ratio = float(bounds.width * 0.8) / float(juce::jmax(1, bounds.height));
    int reductRatio = juce::jmax(1, juce::roundToInt(ratio));
    if (!onlyVertical) {
        {
            int numLines = int(minorLineOrder / reductRatio);
            numLines = juce::jlimit(2, 256, NumberUtils::nextPower2(numLines));
            float fineY = yScale / numLines;
            grid.horizontalMinor.resize(numLines);
            if (numLines > 0) {
                grid.horizontalMinor.ramp(spec.paddingBottom + fineY, fineY);
            }
        }
        {
            int numLines = int(majorLineOrder / reductRatio);
            numLines = juce::jlimit(2, 64, NumberUtils::nextPower2(numLines));
            float coarseY = yScale / numLines;
            grid.horizontalMajor.resize(numLines - 1);
            if (numLines > 1) {
                grid.horizontalMajor.ramp(spec.paddingBottom + coarseY, coarseY);
            }
        }
    } else {
        grid.horizontalMinor.resize(0);
        grid.horizontalMajor.resize(0);
    }
}

void requireBuffer(Buffer<float> actual, Buffer<float> expected) {
    REQUIRE(actual.size() == expected.size());
    for (int index = 0; index < actual.size(); ++index) {
        CAPTURE(index);
        requireExact(actual[index], expected[index]);
    }
}

void requireGrid(const GridStorage& actual, const GridStorage& expected) {
    requireBuffer(actual.verticalMajor, expected.verticalMajor);
    requireBuffer(actual.verticalMinor, expected.verticalMinor);
    requireBuffer(actual.horizontalMajor, expected.horizontalMajor);
    requireBuffer(actual.horizontalMinor, expected.horizontalMinor);
    actual.requireGuards();
    expected.requireGuards();
}

// Interactor::snapToGrid remains outside this extraction. Its unchanged consumer arithmetic
// must see the very same counts as rendering, not a grid rebased to visible phase/range lines.
std::array<float, 2> originalSnap(const GridStorage& grid, float x, float y) {
    int sizeX = NumberUtils::nextPower2(juce::roundToInt(0.7 * grid.verticalMinor.size()));
    int sizeY = NumberUtils::nextPower2(juce::roundToInt(0.7 * grid.horizontalMinor.size()));
    x *= sizeX;
    x = (float) juce::roundToInt(x);
    x /= sizeX;
    y *= sizeY;
    y = (float) juce::roundToInt(y);
    y /= sizeY;
    return { x, y };
}

void originalConstrain(ZoomRect& rect) {
    const auto constrain = [](float& value, float low, float high) {
        if (value < low) {
            value = low;
        }
        if (value > high) {
            value = high;
        }
    };
    constrain(rect.w, 0.001f, rect.xMaximum - rect.xMinimum);
    constrain(rect.h, 0.005f, rect.yMaximum - rect.yMinimum);
    constrain(rect.x, rect.xMinimum, rect.xMaximum - rect.w);
    constrain(rect.y, rect.yMinimum, rect.yMaximum - rect.h);
}

bool originalValid(const ZoomRect& rect) {
    constexpr float tolerance = 1.0e-5f;
    return rect.xMinimum <= rect.xMaximum + tolerance &&
            rect.yMinimum <= rect.yMaximum + tolerance &&
            rect.w >= -tolerance && rect.h >= -tolerance &&
            rect.x >= rect.xMinimum - tolerance && rect.y >= rect.yMinimum - tolerance &&
            rect.x + rect.w <= rect.xMaximum + tolerance &&
            rect.y + rect.h <= rect.yMaximum + tolerance;
}

// Original ZoomPanel branches, retaining inverse calls after changing rect.w/rect.h.
void originalZoomIn(ZoomRect& rect, const Bounds& bounds, bool commandDown,
                    int mouseX, int mouseY, float ratio, const ZoomAnchors& anchors) {
    OriginalViewport panel { bounds, rect };
    float oldZoom;
    if (commandDown) {
        oldZoom = rect.h;
        float y = 1 - panel.invertY(mouseY);
        float noZoomY = 1 - panel.invertYNoZoom(mouseY);
        bool usualZoom = true;
        rect.h /= ratio;
        if (noZoomY < 0.125f && anchors.top) {
            y = 1 - panel.invertY(0);
        } else if (noZoomY > 0.875f && anchors.bottom) {
            rect.y = (1 - 1 / ratio) * oldZoom + rect.y;
            usualZoom = false;
        } else if (noZoomY > 0.4f && noZoomY < 0.6f && anchors.centre) {
            y = 0.5f;
        }
        if (usualZoom) {
            rect.y = y + (rect.y - y) / ratio;
        }
    } else {
        oldZoom = rect.w;
        float x = panel.invertX(mouseX);
        float noZoomX = panel.invertXNoZoom(mouseX);
        rect.w /= ratio;
        if (noZoomX < 0.125f && anchors.left) {
            x = panel.invertX(0);
            rect.x = x + (rect.x - x) / ratio;
        } else if (noZoomX > 0.875f && anchors.right) {
            rect.x = (1 - 1 / ratio) * oldZoom + rect.x;
        } else {
            rect.x = x + (rect.x - x) / ratio;
        }
    }
}

void originalZoomOut(ZoomRect& rect, const Bounds& bounds, bool commandDown,
                     int mouseX, int mouseY, float ratio) {
    OriginalViewport panel { bounds, rect };
    float oldZoom;
    if (commandDown) {
        oldZoom = rect.h;
        float y = 1 - panel.invertY(mouseY);
        rect.h *= ratio;
        rect.y = y + (rect.y - y) * rect.h / oldZoom;
    } else {
        oldZoom = rect.w;
        float x = panel.invertX(mouseX);
        rect.w *= ratio;
        rect.x = x + (rect.x - x) * rect.w / oldZoom;
    }
}

bool originalContract(ZoomRect& rect, Buffer<float> values) {
    float minY = 1;
    float maxY = 0;
    if (values.empty()) {
        rect.h = 1.f;
        rect.y = 0.f;
        return false;
    }
    values.minmax(minY, maxY);
    float diff = juce::jmax(0.02f, maxY - minY);
    if (diff > 0.25f) {
        diff = 1.f;
    }
    rect.h = diff * 1.4f;
    if (rect.h < 0.02f) {
        rect.h = 0.02f;
    }
    if (rect.h > 1.f) {
        rect.h = 1.f;
    }
    float zy = 1.f - 0.5f * (minY + maxY + rect.h);
    rect.y = juce::jmax(0.f, zy);
    if (rect.y + rect.h > 1.f) {
        rect.y = 1.f - rect.h;
    }
    return true;
}

enum class ZoomEvent { Constrain, HorizontalExtra, VerticalExtra, Scrolled };

class ViewportTestPanel final : public Panel {
public:
    ViewportTestPanel(const Bounds& bounds, const GridSpec& spec = {}, bool horizontal = true, bool vertical = true) :
            SingletonAccessor(nullptr, "ViewportTestPanel")
        ,   Panel(nullptr, "ViewportTestPanel")
        ,   input(nullptr, "ViewportTestInput", Dimensions(Vertex::Phase, Vertex::Amp)) {
        paddingLeft = bounds.paddingLeft;
        paddingRight = bounds.paddingRight;
        vertPadding = bounds.verticalPadding;
        bgPaddingLeft = spec.paddingLeft;
        bgPaddingRight = spec.paddingRight;
        bgPaddingTop = spec.paddingTop;
        bgPaddingBttm = spec.paddingBottom;
        backgroundTimeRelevant = spec.timeRelevant;

        PanelHostContext context;
        context.bounds = { 37.f, 53.f, (float) bounds.width, (float) bounds.height };
        setHostContext(context);
        setInteractor(&input);
        input.associateTo(this, false);
        zoomPanel = std::make_unique<ZoomPanel>(nullptr, ZoomContext(this, nullptr, horizontal, vertical));
        zoomPanel->addListener(this);
    }

    ~ViewportTestPanel() override {
        zoomPanel->removeListener(this);
        setInteractor(nullptr);
    }

    void drawDepthLinesAndVerts() override {}

    void constrainZoom() override {
        events.push_back(ZoomEvent::Constrain);
        Panel::constrainZoom();
    }

    void doZoomExtra(bool commandDown) override {
        events.push_back(commandDown ? ZoomEvent::VerticalExtra : ZoomEvent::HorizontalExtra);
        Panel::doZoomExtra(commandDown);
    }

    void zoomUpdated(int updateSource) override {
        events.push_back(ZoomEvent::Scrolled);
        Panel::zoomUpdated(updateSource);
    }

    void setAnchors(const ZoomAnchors& anchors) {
        zoomPanel->tendZoomToBottom = anchors.bottom;
        zoomPanel->tendZoomToCentre = anchors.centre;
        zoomPanel->tendZoomToLeft = anchors.left;
        zoomPanel->tendZoomToRight = anchors.right;
        zoomPanel->tendZoomToTop = anchors.top;
    }

    ViewportGeometry::GridBuffers grid() {
        return { vertMajorLines, vertMinorLines, horzMajorLines, horzMinorLines };
    }

    std::array<float, 2> snap(float x, float y) {
        Vertex2 point(x, y);
        input.snapToGrid(point);
        return { point.x, point.y };
    }

    std::vector<ZoomEvent> events;

private:
    Interactor input;
};

void requirePanelGrid(ViewportTestPanel& panel, const GridStorage& expected) {
    const auto actual = panel.grid();
    requireBuffer(actual.verticalMajor, expected.verticalMajor);
    requireBuffer(actual.verticalMinor, expected.verticalMinor);
    requireBuffer(actual.horizontalMajor, expected.horizontalMajor);
    requireBuffer(actual.horizontalMinor, expected.horizontalMinor);
}

const Bounds panelBounds[] {
    { 1000, 1000 }, { 641, 239, 3, 3, 3 }, { 257, 511, 7, 11, 5 },
    { 47, 159 }, { 1920, 90, 2, 9, 4 }, { 1, 1 }, { 0, 0 }
};

const ZoomRect zooms[] {
    {}, { 0.137f, 0.219f, 0.631f, 0.417f },
    rangedZoom(-0.25f, -0.125f, 1.5f, 1.25f, -0.5f, 1.5f),
    rangedZoom(0.9375f, 0.5f, 0.0625f, 0.125f, 0.f, 1.9999f)
};

}

TEST_CASE("Viewport scalar conversions retain original padding and inverse arithmetic", "[viewport-geometry]") {
    constexpr float values[] { -0.5f, -0.f, 0.f, 0.0137f, 0.125f, 0.5f, 0.9999f, 1.f, 1.5f, 1.9999f };
    constexpr int pixels[] { -23, -1, 0, 1, 3, 17, 127, 255, 641, 1000, 1921 };

    for (const auto& bounds : panelBounds) {
        for (const auto& zoom : zooms) {
            CAPTURE(bounds.width, bounds.height, bounds.paddingLeft, bounds.paddingRight, bounds.verticalPadding);
            OriginalViewport original { bounds, zoom };
            for (const float value : values) {
                CAPTURE(value);
                requireExact(ViewportGeometry::scaleX(value, bounds, zoom), original.sx(value));
                requireExact(ViewportGeometry::scaleY(value, bounds, zoom), original.sy(value));
                requireExact(ViewportGeometry::scaleXNoZoom(value, bounds),
                             value * (bounds.width - (bounds.paddingLeft + bounds.paddingRight)) + bounds.paddingLeft);
                requireExact(ViewportGeometry::scaleYNoZoom(value, bounds),
                             (1 - value) * (bounds.height - 2 * bounds.verticalPadding) + bounds.verticalPadding);
            }
            for (const int pixel : pixels) {
                CAPTURE(pixel);
                requireExact(ViewportGeometry::invertX(pixel, bounds, zoom), original.invertX(pixel));
                requireExact(ViewportGeometry::invertY(pixel, bounds, zoom), original.invertY(pixel));
                requireExact(ViewportGeometry::invertXNoZoom(pixel, bounds), original.invertXNoZoom(pixel));
                requireExact(ViewportGeometry::invertYNoZoom(pixel, bounds), original.invertYNoZoom(pixel));
                requireExact(ViewportGeometry::invertDeltaX(pixel, bounds, zoom), pixel / float(bounds.width) * zoom.w);
                requireExact(ViewportGeometry::invertDeltaY(pixel, bounds, zoom), (-pixel) / float(bounds.height) * zoom.h);
            }
        }
    }
}

TEST_CASE("Viewport buffer transforms retain the original vector operation order", "[viewport-geometry][buffer]") {
    const std::array<float, 10> source { -0.5f, -0.f, 0.f, 0.0137f, 0.125f, 0.5f, 0.9999f, 1.f, 1.5f, 1.9999f };
    for (const auto& bounds : panelBounds) {
        for (const auto& zoom : zooms) {
            for (int operation = 0; operation < 4; ++operation) {
                CAPTURE(bounds.width, bounds.height, zoom.x, zoom.y, zoom.w, zoom.h, operation);
                auto actual = source;
                auto expected = source;
                Buffer<float> output(actual.data(), (int) actual.size());
                Buffer<float> reference(expected.data(), (int) expected.size());
                if (operation == 0) {
                    float sumX = -zoom.x;
                    float multX = (bounds.width - bounds.paddingLeft - bounds.paddingRight) / zoom.w;
                    reference.add(sumX).mul(multX).add(bounds.paddingLeft);
                    ViewportGeometry::scaleX(output, bounds, zoom);
                } else if (operation == 1) {
                    float multY = (bounds.height - 2 * bounds.verticalPadding) / zoom.h;
                    float sumY = 1 - zoom.y;
                    reference.mul(-1).add(sumY).mul(multY).add(bounds.verticalPadding);
                    ViewportGeometry::scaleY(output, bounds, zoom);
                } else if (operation == 2) {
                    float multX = bounds.width - (bounds.paddingLeft + bounds.paddingRight);
                    reference.mul(multX).add(bounds.paddingLeft);
                    ViewportGeometry::scaleXNoZoom(output, bounds);
                } else {
                    float multY = bounds.height - 2.f * (float) bounds.verticalPadding;
                    float sumY = 1.f;
                    reference.mul(-1.f).add(sumY).mul(multY).add(bounds.verticalPadding);
                    ViewportGeometry::scaleYNoZoom(output, bounds);
                }
                requireBuffer(output, reference);
            }
        }
    }
}

TEST_CASE("Shared grid buffers retain original lines and snapping inputs across ranges", "[viewport-geometry][grid]") {
    const GridSpec specs[] {
        {}, { 0.f, 0.f, 0.f, 0.f, true },
        { 0.125f, 0.0625f, 0.2f, 0.05f, false },
        { 0.03125f, 0.09375f, 0.125f, 0.0625f, true }
    };
    for (const auto& bounds : panelBounds) {
        for (const auto& zoom : zooms) {
            for (const auto& spec : specs) {
                CAPTURE(bounds.width, bounds.height, zoom.x, zoom.w, zoom.xMaximum, spec.timeRelevant);
                GridStorage actual;
                GridStorage expected;
                auto* horizontalMajor = actual.horizontalMajor.get();
                auto* horizontalMinor = actual.horizontalMinor.get();
                for (const bool onlyVertical : { false, true, false }) {
                    originalGrid(bounds, zoom, spec, expected, onlyVertical);
                    ViewportGeometry::updateGrid(bounds, zoom, spec, actual.views(), onlyVertical);
                    requireGrid(actual, expected);
                    REQUIRE(actual.horizontalMajor.get() == horizontalMajor);
                    REQUIRE(actual.horizontalMinor.get() == horizontalMinor);
                    if (!onlyVertical) {
                        for (const float coordinate : { -0.5f, -0.0078125f, 0.f, 0.137f, 0.5f, 0.9999f, 1.9999f }) {
                            const auto snapped = originalSnap(actual, coordinate, coordinate);
                            const auto reference = originalSnap(expected, coordinate, coordinate);
                            requireExact(snapped[0], reference[0]);
                            requireExact(snapped[1], reference[1]);
                        }
                    }
                }
            }
        }
    }

    GridStorage grid;
    ViewportGeometry::updateGrid({ 600, 300 }, ZoomRect(), {}, grid.views());
    REQUIRE(grid.verticalMinor.size() == 65);
    REQUIRE(grid.horizontalMinor.size() == 32);
    const auto snapped = originalSnap(grid, 0.137f, 0.137f);
    requireExact(snapped[0], 9.f / 64.f);
    requireExact(snapped[1], 4.f / 32.f);
    requireExact(originalSnap(grid, 1.9999f, -0.5f)[0], 2.f);
    requireExact(originalSnap(grid, 1.9999f, -0.5f)[1], -0.5f);
}

TEST_CASE("Shared grid preserves all 257 capped entries without overrunning caller storage", "[viewport-geometry][grid]") {
    const ZoomRect zoom(0.75f, 0.f, 0.015625f, 1.f);
    const GridSpec spec { 0.5f, 0.f, 0.f, 0.f, true };
    GridStorage actual;
    GridStorage expected;
    REQUIRE(originalValid(zoom));

    // Original fine step: 1/1024; start/end indices: 256/784; capped count: 256 + 1.
    originalGrid({ 800, 400 }, zoom, spec, expected, false);
    ViewportGeometry::updateGrid({ 800, 400 }, zoom, spec, actual.views());
    REQUIRE(expected.verticalMinor.size() == 257);
    REQUIRE(actual.verticalMinor.size() == 257);
    requireGrid(actual, expected);
    requireExact(actual.verticalMinor.front(), 0.75f);
    requireExact(actual.verticalMinor.back(), 1.f);
    requireExact(actual.verticalMinor[256] - actual.verticalMinor[255], 1.f / 1024.f);
    REQUIRE(actual.minorX[257] == GridStorage::sentinel);
}

TEST_CASE("Viewport zoom constraints preserve sequential original clamps and validation", "[viewport-geometry][zoom]") {
    const ZoomRect cases[] {
        {}, { -0.5f, 1.5f, -0.2f, 3.f }, { 0.7f, -0.1f, 2.f, 0.f },
        rangedZoom(-1.f, 2.f, 3.f, 0.00001f, -0.5f, 1.5f),
        rangedZoom(0.5f, -0.5f, 0.25f, 0.5f, 0.f, 0.0001f),
        rangedZoom(2.f, 3.f, 0.1f, 0.1f, 1.f, -1.f),
        { -0.000001f, 0.f, 1.f, 1.f }, { -0.0001f, 0.f, 1.f, 1.f },
        { std::numeric_limits<float>::quiet_NaN(), 0.f, 1.f, 1.f }
    };
    for (const auto& initial : cases) {
        auto actual = initial;
        auto expected = initial;
        REQUIRE(ViewportGeometry::isValidZoom(actual) == originalValid(expected));
        originalConstrain(expected);
        ViewportGeometry::constrainZoom(actual);
        requireZoom(actual, expected);
        REQUIRE(ViewportGeometry::isValidZoom(actual) == originalValid(expected));
    }
}

TEST_CASE("Viewport zoom gestures retain all original edge and centre anchors", "[viewport-geometry][zoom]") {
    constexpr float positions[] {
        -0.01f, 0.f, 0.124f, 0.125f, 0.126f, 0.399f, 0.4f, 0.401f, 0.5f,
        0.599f, 0.6f, 0.601f, 0.874f, 0.875f, 0.876f, 1.f, 1.01f
    };
    const Bounds boundsCases[] { { 1000, 1000 }, { 641, 239, 3, 3, 3 }, { 257, 511, 7, 11, 5 } };
    for (const auto& bounds : boundsCases) {
        for (const auto& initial : zooms) {
            for (int mask = 0; mask < 32; ++mask) {
                const ZoomAnchors anchors { (mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0,
                                            (mask & 8) != 0, (mask & 16) != 0 };
                for (const float position : positions) {
                    const int mouseX = juce::roundToInt(position * bounds.width);
                    const int mouseY = juce::roundToInt(position * bounds.height);
                    for (const float ratio : { 1.f, 1.259921f, 2.f }) {
                        for (const bool vertical : { false, true }) {
                            CAPTURE(bounds.width, bounds.height, mask, position, ratio, vertical);
                            auto actual = initial;
                            auto expected = initial;
                            const auto axis = vertical ? Axis::Vertical : Axis::Horizontal;
                            originalZoomIn(expected, bounds, vertical, mouseX, mouseY, ratio, anchors);
                            ViewportGeometry::zoomIn(actual, bounds, axis, mouseX, mouseY, ratio, anchors);
                            requireZoom(actual, expected);
                            originalConstrain(expected);
                            ViewportGeometry::constrainZoom(actual);
                            requireZoom(actual, expected);
                            originalZoomOut(expected, bounds, vertical, mouseX, mouseY, ratio);
                            ViewportGeometry::zoomOut(actual, bounds, axis, mouseX, mouseY, ratio);
                            requireZoom(actual, expected);
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("Panel rendering and original interactor snapping consume the shared grid", "[viewport-geometry][integration][grid]") {
    juce::ScopedJuceInitialiser_GUI gui;
    const Bounds bounds { 641, 239, 3, 7, 5 };
    const GridSpec specs[] { {}, { 0.5f, 0.f, 0.f, 0.f, true } };
    const ZoomRect positions[] {
        {}, { 0.75f, 0.f, 0.015625f, 1.f },
        rangedZoom(-0.25f, -0.125f, 1.5f, 1.25f, -0.5f, 1.5f),
        rangedZoom(0.9375f, 0.5f, 0.0625f, 0.125f, 0.f, 1.9999f)
    };
    for (const auto& spec : specs) {
        ViewportTestPanel panel(bounds, spec);
        GridStorage expected;
        for (const auto& zoom : positions) {
            panel.getZoomPanel()->rect = zoom;
            panel.updateBackground();
            originalGrid(bounds, zoom, spec, expected, false);
            requirePanelGrid(panel, expected);
            const auto grid = panel.grid();
            const auto verticalStart = reinterpret_cast<std::uintptr_t>(grid.verticalMinor.get());
            const auto horizontalStart = reinterpret_cast<std::uintptr_t>(grid.horizontalMinor.get());
            REQUIRE((verticalStart + grid.verticalMinor.size() * sizeof(float) <= horizontalStart ||
                     horizontalStart + grid.horizontalMinor.size() * sizeof(float) <= verticalStart));
            if (spec.timeRelevant && zoom.w == 0.015625f) {
                REQUIRE(grid.verticalMinor.size() == 257);
                requireExact(grid.verticalMinor.back(), 1.f);
                requireExact(grid.horizontalMinor.front(), expected.horizontalMinor.front());
            }
            for (const float coordinate : { -0.5f, -0.0078125f, 0.f, 0.137f, 0.9999f, 1.9999f }) {
                const auto actual = panel.snap(coordinate, coordinate);
                const auto reference = originalSnap(expected, coordinate, coordinate);
                requireExact(actual[0], reference[0]);
                requireExact(actual[1], reference[1]);
            }

            panel.updateBackground(true);
            originalGrid(bounds, zoom, spec, expected, true);
            requirePanelGrid(panel, expected);
            panel.updateBackground();
            originalGrid(bounds, zoom, spec, expected, false);
            requirePanelGrid(panel, expected);
        }
    }
}

TEST_CASE("Panel conversion entry points retain original explicit bounds and padding", "[viewport-geometry][integration]") {
    juce::ScopedJuceInitialiser_GUI gui;
    const Bounds bounds { 641, 239, 3, 7, 5 };
    ViewportTestPanel panel(bounds);
    for (const auto& zoom : zooms) {
        panel.getZoomPanel()->rect = zoom;
        OriginalViewport reference { bounds, zoom };
        for (const float value : { -0.5f, 0.f, 0.137f, 0.5f, 1.f, 1.9999f }) {
            requireExact(panel.sx(value), reference.sx(value));
            requireExact(panel.sy(value), reference.sy(value));
            requireExact(panel.sxnz(value), value * (bounds.width - (bounds.paddingLeft + bounds.paddingRight)) + bounds.paddingLeft);
            requireExact(panel.synz(value), (1 - value) * (bounds.height - 2 * bounds.verticalPadding) + bounds.verticalPadding);
        }
        for (const int pixel : { -23, 0, 3, 17, 127, 239, 641 }) {
            requireExact(panel.invertScaleX(pixel), reference.invertX(pixel));
            requireExact(panel.invertScaleY(pixel), reference.invertY(pixel));
            requireExact(panel.invertScaleXNoZoom(pixel), reference.invertXNoZoom(pixel));
            requireExact(panel.invertScaleYNoZoom(pixel), reference.invertYNoZoom(pixel));
            requireExact(panel.invScaleXNoDisp(pixel), pixel / float(bounds.width) * zoom.w);
            requireExact(panel.invScaleYNoDisp(pixel), (-pixel) / float(bounds.height) * zoom.h);
        }

        const std::array<float, 5> source { -0.5f, 0.f, 0.137f, 0.5f, 1.9999f };
        for (int operation = 0; operation < 4; ++operation) {
            auto actual = source;
            auto expected = source;
            Buffer<float> output(actual.data(), (int) actual.size());
            Buffer<float> oracle(expected.data(), (int) expected.size());
            if (operation == 0) {
                const float scale = (bounds.width - bounds.paddingLeft - bounds.paddingRight) / zoom.w;
                oracle.add(-zoom.x).mul(scale).add(bounds.paddingLeft);
                panel.applyScaleX(output);
            } else if (operation == 1) {
                const float scale = (bounds.height - 2 * bounds.verticalPadding) / zoom.h;
                oracle.mul(-1).add(1 - zoom.y).mul(scale).add(bounds.verticalPadding);
                panel.applyScaleY(output);
            } else if (operation == 2) {
                oracle.mul(bounds.width - (bounds.paddingLeft + bounds.paddingRight)).add(bounds.paddingLeft);
                panel.applyNoZoomScaleX(output);
            } else {
                const float scale = bounds.height - 2.f * (float) bounds.verticalPadding;
                oracle.mul(-1.f).add(1.f).mul(scale).add(bounds.verticalPadding);
                panel.applyNoZoomScaleY(output);
            }
            requireBuffer(output, oracle);
        }
    }
}

TEST_CASE("ZoomPanel delegates repeated zoom gestures with original listener ordering", "[viewport-geometry][integration][zoom]") {
    juce::ScopedJuceInitialiser_GUI gui;
    const Bounds bounds { 1000, 1000, 3, 7, 5 };
    ViewportTestPanel panel(bounds);
    auto& host = *panel.getZoomPanel();
    for (int mask = 0; mask < 32; ++mask) {
        const ZoomAnchors anchors { (mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0,
                                    (mask & 8) != 0, (mask & 16) != 0 };
        panel.setAnchors(anchors);
        for (const bool vertical : { false, true }) {
            auto expected = ZoomRect(0.137f, 0.219f, 0.631f, 0.417f);
            host.rect = expected;
            for (const int position : { 50, 500, 950 }) {
                panel.events.clear();
                originalZoomIn(expected, bounds, vertical, position, position, 1.259921f, anchors);
                originalConstrain(expected);
                host.zoomIn(vertical, position, position);
                requireZoom(host.rect, expected);
                REQUIRE(panel.events == std::vector<ZoomEvent> {
                    ZoomEvent::Constrain, vertical ? ZoomEvent::VerticalExtra : ZoomEvent::HorizontalExtra
                });
                REQUIRE(host.validateRect("viewport-integration"));
            }
            panel.events.clear();
            originalZoomOut(expected, bounds, vertical, 173, 173, 1.259921f);
            originalConstrain(expected);
            host.zoomOut(vertical, 173, 173);
            requireZoom(host.rect, expected);
            REQUIRE(panel.events == std::vector<ZoomEvent> {
                ZoomEvent::Constrain, vertical ? ZoomEvent::VerticalExtra : ZoomEvent::HorizontalExtra
            });
        }
    }
}

TEST_CASE("ZoomPanel retains scrollbar pan clamping and fit notification lifecycle", "[viewport-geometry][integration][zoom]") {
    juce::ScopedJuceInitialiser_GUI gui;
    ViewportTestPanel panel({ 641, 239, 3, 7, 5 });
    auto& host = *panel.getZoomPanel();
    auto expected = ZoomRect(0.25f, 0.25f, 0.5f, 0.5f);
    host.rect = expected;
    host.panelZoomChanged(false);
    juce::ScrollBar reference(false);
    reference.setRangeLimits(expected.xMinimum, expected.xMaximum);
    reference.setCurrentRange(expected.x, expected.w, juce::dontSendNotification);

    for (const float delta : { 0.f, 0.125f, -0.25f, 3.f, 3.f, -3.f }) {
        panel.events.clear();
        const double previousStart = reference.getCurrentRangeStart();
        reference.setCurrentRangeStart(expected.x - expected.w * delta, juce::dontSendNotification);
        expected.x = (float) reference.getCurrentRangeStart();
        expected.w = (float) reference.getCurrentRangeSize();
        host.panHorizontal(delta);
        requireZoom(host.rect, expected);
        REQUIRE(panel.events.size() == (reference.getCurrentRangeStart() != previousStart ? 1 : 0));
        if (!panel.events.empty()) {
            REQUIRE(panel.events.front() == ZoomEvent::Scrolled);
        }
    }

    std::array<float, 3> samples { 0.45f, 0.5f, 0.55f };
    for (const int size : { 3, 0 }) {
        panel.events.clear();
        Buffer<float> values(samples.data(), size);
        const bool notify = originalContract(expected, values);
        if (notify) {
            originalConstrain(expected);
        }
        host.contractToRange(values);
        requireZoom(host.rect, expected);
        REQUIRE(panel.events.size() == (notify ? 2 : 0));
    }

    panel.events.clear();
    expected.x = 0;
    expected.w *= 0.2f;
    originalConstrain(expected);
    host.zoomToAttack();
    requireZoom(host.rect, expected);
    REQUIRE(panel.events == std::vector<ZoomEvent> { ZoomEvent::Constrain, ZoomEvent::HorizontalExtra });

    expected.x = expected.xMinimum;
    expected.w = expected.xMaximum - expected.xMinimum;
    expected.y = expected.yMinimum;
    expected.h = expected.yMaximum - expected.yMinimum;
    originalConstrain(expected);
    host.zoomToFull();
    requireZoom(host.rect, expected);

    ViewportTestPanel noHorizontal({ 641, 239 }, {}, false, true);
    noHorizontal.getZoomPanel()->rect = ZoomRect(0.25f, 0.25f, 0.5f, 0.5f);
    const auto unchanged = noHorizontal.getZoomPanel()->rect;
    noHorizontal.getZoomPanel()->panHorizontal(0.25f);
    requireZoom(noHorizontal.getZoomPanel()->rect, unchanged);
    REQUIRE(noHorizontal.events.empty());
}

TEST_CASE("Viewport pan fit attack and full range retain original geometry", "[viewport-geometry][zoom]") {
    std::array<float, 5> samples[] {
        { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
        { 0.001f, 0.003f, 0.005f, 0.01f, 0.02f },
        { 0.45f, 0.55f, 0.5f, 0.49f, 0.51f },
        { -0.25f, 0.f, 0.5f, 1.f, 1.25f },
        { 0.95f, 0.96f, 0.99f, 1.f, 0.97f }
    };
    for (const auto& initial : zooms) {
        for (const float delta : { -3.f, -0.25f, -0.001f, 0.f, 0.001f, 0.25f, 3.f }) {
            requireExact(ViewportGeometry::horizontalPanStart(initial, delta), initial.x - initial.w * delta);
        }
        for (auto& values : samples) {
            for (const int size : { 0, 1, 5 }) {
                auto actual = initial;
                auto expected = initial;
                Buffer<float> input(values.data(), size);
                const bool notify = originalContract(expected, input);
                REQUIRE(ViewportGeometry::contractToRange(actual, input) == notify);
                requireZoom(actual, expected);
            }
        }
        auto actual = initial;
        auto expected = initial;
        expected.x = 0;
        expected.w *= 0.2f;
        ViewportGeometry::zoomToAttack(actual);
        requireZoom(actual, expected);
        for (const bool horizontal : { false, true }) {
            for (const bool vertical : { false, true }) {
                actual = initial;
                expected = initial;
                if (horizontal) {
                    expected.x = expected.xMinimum;
                    expected.w = expected.xMaximum - expected.xMinimum;
                }
                if (vertical) {
                    expected.y = expected.yMinimum;
                    expected.h = expected.yMaximum - expected.yMinimum;
                }
                ViewportGeometry::zoomToFull(actual, horizontal, vertical);
                requireZoom(actual, expected);
            }
        }
    }
}
