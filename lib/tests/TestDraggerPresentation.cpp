#include <array>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include "UI/Layout/Dragger.h"
#include "UI/Layout/DraggerGesture.h"
#include "UI/Layout/PanelPair.h"
#include "UI/Layout/PanelSplitGeometry.h"
#include "UI/Presentation/DraggerPresentation.h"

namespace {

using PanelSplitGeometry::Constraints;
using RectValues = std::array<int, 4>;

// Independent pre-extraction Dragger::resized recipe, including the five-pixel tail.
juce::Image originalDots(bool sideBySide) {
    auto dots = sideBySide ? juce::Image(juce::Image::RGB, 1, 80, true)
                           : juce::Image(juce::Image::RGB, 80, 1, true);
    juce::Graphics graphics(dots);
    graphics.setColour(juce::Colour::greyLevel(0.08f));
    graphics.fillRect(dots.getBounds());
    juce::Image::BitmapData data(dots, juce::Image::BitmapData::readWrite);

    if (!sideBySide) {
        const int widthInc = 3;
        for (int i = 0; i < dots.getWidth() / widthInc - 1; ++i) {
            data.setPixelColour(i * widthInc + 1, 0, juce::Colour::greyLevel(0.15f));
            data.setPixelColour(i * widthInc + 2, 0, juce::Colour::greyLevel(0.4f));
        }
    } else {
        const int heightInc = 3;
        for (int i = 0; i < dots.getHeight() / heightInc - 1; ++i) {
            data.setPixelColour(0, i * heightInc + 1, juce::Colour::greyLevel(0.15f));
            data.setPixelColour(0, i * heightInc + 2, juce::Colour::greyLevel(0.4f));
        }
    }

    return dots;
}

// Independent pre-extraction Dragger::paint placement and background, not the new frame.
// The rectangle overload leaves unsupported tiny fills empty without the coordinate overload's assertion.
void paintOriginal(juce::Graphics& graphics, int width, int height, bool sideBySide, const juce::Image& dots) {
    graphics.setColour(juce::Colour::greyLevel(0.1f));
    if (!sideBySide) {
        graphics.fillRect(juce::Rectangle<int>(0, 2, width, height - 4));
        graphics.drawImageAt(dots, (width - dots.getWidth()) / 2, height / 2);
    } else {
        graphics.fillRect(juce::Rectangle<int>(2, 0, width - 6, height));
        graphics.drawImageAt(dots, width / 2 - 1, (height - dots.getHeight()) / 2);
    }
}

template<class Painter>
juce::Image painted(int width, int height, const Painter& painter) {
    juce::Image image(juce::Image::ARGB, width, height, true);
    juce::Graphics graphics(image);
    graphics.fillAll(juce::Colours::magenta);
    painter(graphics);
    return image;
}

void requireSamePixels(const juce::Image& actual, const juce::Image& expected) {
    REQUIRE(actual.getBounds() == expected.getBounds());
    for (int y = 0; y < actual.getHeight(); ++y) {
        for (int x = 0; x < actual.getWidth(); ++x) {
            CAPTURE(x, y);
            REQUIRE(actual.getPixelAt(x, y) == expected.getPixelAt(x, y));
        }
    }
}

class RecordingBounded : public Bounded {
public:
    void setBounds(int x, int y, int width, int height) override {
        received = { x, y, width, height };
        ++placements;
    }

    juce::Rectangle<int> getBounds() const override {
        return { received[0], received[1], received[2], received[3] };
    }

    int getWidth() override {
        ++widthReads;
        return received[2];
    }

    int getHeight() override {
        ++heightReads;
        return received[3];
    }

    int getX() override { return received[0]; }
    int getY() override { return received[1]; }

    RectValues received {};
    int widthReads {};
    int heightReads {};
    int placements {};
};

struct ResizeOnStart : Dragger::Listener {
    explicit ResizeOnStart(PanelPair& pair) : pair(pair) {}

    void dragStarted() override {
        ++starts;
        pair.setPortion(0.25f);
        pair.resized();
    }

    void dragEnded() override {
        ++ends;
    }

    PanelPair& pair;
    int starts {};
    int ends {};
};

juce::MouseEvent pointerEvent(Dragger& dragger, int deltaX = 0, int deltaY = 0, bool buttonDown = true) {
    const juce::Point<float> origin { 7.f, 11.f };
    const juce::Point<float> position { origin.x + float(deltaX), origin.y + float(deltaY) };
    const int modifiers = buttonDown ? juce::ModifierKeys::leftButtonModifier : 0;
    return { juce::Desktop::getInstance().getMainMouseSource(), position, juce::ModifierKeys(modifiers),
             1.f, 0.f, 0.f, 0.f, 0.f, &dragger, &dragger, juce::Time(2), origin,
             juce::Time(1), 1, deltaX != 0 || deltaY != 0 };
}

RectValues values(const PanelSplitGeometry::Rect& rect) {
    return { rect.x, rect.y, rect.width, rect.height };
}

void requireLayout(PanelPair& pair, const RecordingBounded& first, const RecordingBounded& second,
                   const Dragger& dragger, const Constraints& constraints) {
    const auto layout = PanelSplitGeometry::splitBounds(
            { pair.getX(), pair.getY(), pair.getWidth(), pair.getHeight() },
            pair.sideBySide, pair.getPortion(), pair.getBorder(), constraints);
    REQUIRE(first.received == values(layout.first));
    REQUIRE(second.received == values(layout.second));
    REQUIRE(dragger.getBounds() == juce::Rectangle<int>(
            layout.dragger.x, layout.dragger.y, layout.dragger.width, layout.dragger.height));
}

void requireCapturedOnce(const RecordingBounded& first, const RecordingBounded& second, bool sideBySide) {
    REQUIRE(first.widthReads == (sideBySide ? 1 : 0));
    REQUIRE(second.widthReads == (sideBySide ? 1 : 0));
    REQUIRE(first.heightReads == (sideBySide ? 0 : 1));
    REQUIRE(second.heightReads == (sideBySide ? 0 : 1));
}

struct GestureFixture {
    GestureFixture(bool sideBySide, const Constraints& constraints) :
            constraints (constraints)
        ,   pair        (nullptr, &first, &second, sideBySide, 0.6f, "gesture oracle", 6,
                         constraints.minFirst, constraints.maxFirst, constraints.minSecond, constraints.maxSecond)
        ,   dragger     (nullptr)
        ,   listener    (pair) {
        pair.setDragger(&dragger);
        dragger.addListener(&listener);
        pair.setBounds(37, 53, 406, 206);
    }

    void begin() {
        dragger.mouseDown(pointerEvent(dragger));
        REQUIRE(listener.starts == 1);
        REQUIRE(listener.ends == 0);
        REQUIRE(pair.getPortion() == 0.25f);
        captured = { first.received[pair.sideBySide ? 2 : 3], second.received[pair.sideBySide ? 2 : 3] };
        nativeGesture.begin(captured.firstExtent, captured.secondExtent);
        requireCapturedOnce(first, second, pair.sideBySide);
    }

    void move(int delta) {
        dragger.mouseDrag(pointerEvent(dragger, pair.sideBySide ? delta : 73, pair.sideBySide ? -91 : delta));
        const float originalPortion = float(captured.firstExtent + delta)
                                    / float(captured.firstExtent + captured.secondExtent);
        REQUIRE(pair.getPortion() == originalPortion);
        REQUIRE(nativeGesture.portion(delta) == originalPortion);
        requireLayout(pair, first, second, dragger, constraints);
        requireCapturedOnce(first, second, pair.sideBySide);
        REQUIRE(listener.starts == 1);
        REQUIRE(listener.ends == 0);
    }

    void resize() {
        pair.setBounds(-19, 71, 806, 606);
        requireLayout(pair, first, second, dragger, constraints);
        requireCapturedOnce(first, second, pair.sideBySide);
    }

    void end() {
        const float finalPortion = pair.getPortion();
        const std::array<int, 2> placements { first.placements, second.placements };
        dragger.mouseUp(pointerEvent(dragger, 5000, -5000, false));
        REQUIRE(listener.starts == 1);
        REQUIRE(listener.ends == 1);
        REQUIRE(pair.getPortion() == finalPortion);
        const std::array<int, 2> finalPlacements { first.placements, second.placements };
        REQUIRE(finalPlacements == placements);
        requireCapturedOnce(first, second, pair.sideBySide);
    }

    const Constraints& constraints;
    RecordingBounded first;
    RecordingBounded second;
    PanelPair pair;
    Dragger dragger;
    ResizeOnStart listener;
    DraggerGesture::Capture captured;
    DraggerGesture nativeGesture;
};

}

TEST_CASE("Dragger frames retain asymmetric insets and integer grip placement", "[dragger][presentation]") {
    struct Case {
        int width;
        int height;
        bool sideBySide;
        juce::Rectangle<int> fill;
        juce::Rectangle<int> grip;
    };
    const std::array<Case, 8> cases {{
        { 149, 9, false, { 0, 2, 149, 5 }, { 34, 4, 80, 1 } },
        { 11, 113, true, { 2, 0, 5, 113 }, { 4, 16, 1, 80 } },
        { 79, 6, false, { 0, 2, 79, 2 }, { 0, 3, 80, 1 } },
        { 8, 79, true, { 2, 0, 2, 79 }, { 3, 0, 1, 80 } },
        { 1, 1, false, { 0, 2, 1, -3 }, { -39, 0, 80, 1 } },
        { 1, 1, true, { 2, 0, -5, 1 }, { -1, -39, 1, 80 } },
        { 80, 4, false, { 0, 2, 80, 0 }, { 0, 2, 80, 1 } },
        { 6, 80, true, { 2, 0, 0, 80 }, { 2, 0, 1, 80 } }
    }};

    for (const auto& entry : cases) {
        CAPTURE(entry.width, entry.height, entry.sideBySide);
        const auto frame = DraggerPresentation::frame(entry.width, entry.height, entry.sideBySide);
        REQUIRE(frame.fill.bounds == entry.fill);
        REQUIRE(frame.gripRect == entry.grip);
        REQUIRE(frame.fill.colour == juce::Colour::greyLevel(0.1f));
        REQUIRE(frame.gripColour == juce::Colour::greyLevel(0.08f));
        REQUIRE(frame.stippleRects.size() == 50);
    }
}

TEST_CASE("Dragger presenter and original caller match the pre-extraction pixel recipe", "[dragger][presentation][pixels]") {
    juce::ScopedJuceInitialiser_GUI gui;
    constexpr std::array<int, 2> sizes[] {
        { 1, 1 }, { 3, 5 }, { 6, 2 }, { 7, 9 }, { 8, 57 }, { 9, 81 },
        { 11, 113 }, { 79, 6 }, { 80, 7 }, { 81, 9 }, { 149, 5 }, { 203, 11 }
    };

    for (const bool sideBySide : { false, true }) {
        RecordingBounded first;
        RecordingBounded second;
        PanelPair pair(nullptr, &first, &second, sideBySide, 0.5f, "pixel oracle");
        Dragger dragger(nullptr);
        pair.setDragger(&dragger);
        const auto dots = originalDots(sideBySide);

        for (const auto& size : sizes) {
            CAPTURE(sideBySide, size[0], size[1]);
            dragger.setSize(size[0], size[1]);
            const auto frame = DraggerPresentation::frame(size[0], size[1], sideBySide);
            const auto expected = painted(size[0], size[1], [&](juce::Graphics& graphics) {
                paintOriginal(graphics, size[0], size[1], sideBySide, dots);
            });
            requireSamePixels(painted(size[0], size[1], [&](juce::Graphics& graphics) {
                DraggerPresentation::paint(graphics, frame);
            }), expected);
            requireSamePixels(painted(size[0], size[1], [&](juce::Graphics& graphics) {
                dragger.paint(graphics);
            }), expected);
        }
    }
}

TEST_CASE("Dragger gesture keeps raw float overshoot and only two captured extents", "[dragger][gesture]") {
    static_assert(std::is_trivially_copyable_v<DraggerGesture>);
    static_assert(sizeof(DraggerGesture) == 2 * sizeof(int));
    struct Case {
        int first;
        int second;
        int delta;
        float portion;
    };
    constexpr Case cases[] {
        { 113, 281, 0, 113.f / 394.f },
        { 113, 281, -200, -87.f / 394.f },
        { 113, 281, 600, 713.f / 394.f },
        { 1, 2, 1, 2.f / 3.f },
        { 0, 31, -17, -17.f / 31.f },
        { 31, 0, 17, 48.f / 31.f },
        { -7, 31, 8, 1.f / 24.f },
        { 31, -7, -8, 23.f / 24.f },
        { 16'777'217, 511, 1, 16'777'218.f / 16'777'728.f }
    };

    DraggerGesture gesture;
    for (const auto& entry : cases) {
        CAPTURE(entry.first, entry.second, entry.delta);
        gesture.begin(entry.first, entry.second);
        REQUIRE(gesture.portion(entry.delta) == entry.portion);
        REQUIRE(gesture.portion(0) == float(entry.first) / float(entry.first + entry.second));
    }
}

TEST_CASE("Dragger captures after listeners and keeps that capture through constrained relayout", "[dragger][gesture][layout]") {
    juce::ScopedJuceInitialiser_GUI gui;
    constexpr Constraints limits[] {
        {}, { 40, 280, 60, 310 }, { 80, 30, 90, 10 }
    };

    for (const bool sideBySide : { false, true }) {
        for (const auto& constraints : limits) {
            CAPTURE(sideBySide, constraints.minFirst, constraints.maxFirst, constraints.minSecond, constraints.maxSecond);
            GestureFixture fixture(sideBySide, constraints);
            fixture.begin();
            fixture.move(-225);
            REQUIRE(fixture.pair.getPortion() < 0.f);
            fixture.resize();
            fixture.move(525);
            REQUIRE(fixture.pair.getPortion() > 1.f);
            fixture.move(17);
            fixture.end();
        }
    }
}
