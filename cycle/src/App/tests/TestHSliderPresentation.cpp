#include <array>
#include <cstring>
#include <optional>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <Obj/Color.h>
#include <UI/MiscGraphics.h>
#include <Util/NumberUtils.h>
#include <Util/Util.h>

#include "../../UI/CycleGraphicsUtils.h"
#include "../../UI/Widgets/HSlider.h"

namespace {

class PaintHarness {
public:
    PaintHarness() :
            constants (&repo)
        ,   graphics   (&repo)
        ,   assets     (&repo) {
        repo.addExternal(&constants);
        repo.addExternal(&graphics);
        repo.addExternal(&assets);
      #if JUCE_WINDOWS
        constants.setConstant(Constants::FontFace, String("Verdana"));
      #elif JUCE_MAC
        constants.setConstant(Constants::FontFace, String("Helvetica"));
      #else
        constants.setConstant(Constants::FontFace, String("Ubuntu"));
      #endif
        graphics.init();
    }

    ScopedJuceInitialiser_GUI juce;
    SingletonRepo repo;
    AppConstants constants;
    MiscGraphics graphics;
    CycleGraphicsUtils assets;
};

class PaintSlider : public HSlider {
public:
    using HSlider::HSlider;

    void setFeedback(std::optional<float> value) {
        drawsValue = value.has_value();
        currentValue = value.value_or(0.f);
    }
};

struct PaintState {
    bool horizontal;
    std::optional<float> feedback;
};

// Frozen before production extraction on 2026-10-24. These are the ORIGINAL
// HSlider position/paintFirst/paintSecond bodies, not a renderer of the new spec.
// Keep the original arithmetic, draw calls, opacity ordering and font measurement.
int originalPosition(HSlider& slider, bool horizontal) {
    return horizontal ?
            int(slider.getWidth() * (slider.getValue() / slider.getMaximum())) :
            int(slider.getHeight() * (1 - slider.getValue() / slider.getMaximum()));
}

void originalFirst(HSlider& slider, Graphics& g, PaintHarness& harness, bool horizontal) {
    if (slider.isEnabled()) {
        harness.assets.fillBlackground(&slider, g);

        if (horizontal) {
            for (int i = 0; i < slider.getHeight() / 2 + 1; ++i) {
                g.setColour(Colours::black);
                g.drawHorizontalLine(i * 2, 0, slider.getWidth());
            }
        } else {
            for (int i = 0; i < slider.getWidth() / 2 + 1; ++i) {
                g.setColour(Colours::black);
                g.drawVerticalLine(i * 2, 0, slider.getHeight());
            }
        }
    }
}

void originalSecond(HSlider& slider, Graphics& g, PaintHarness& harness, const PaintState& state) {
    int width = slider.getWidth();
    int height = slider.getHeight();
    int maxSize = state.horizontal ? width : height;
    int start = originalPosition(slider, state.horizontal);
    NumberUtils::constrain<int>(start, 0, maxSize - 1);

    ColourGradient gradient;
    gradient.addColour(0.0f, slider.colour.withAlpha(0.85f));
    gradient.addColour(0.25f, slider.colour.withAlpha(0.48f));
    gradient.addColour(0.75f, slider.colour.withAlpha(0.48f));
    gradient.addColour(1.0f, slider.colour.withAlpha(0.85f));
    gradient.isRadial = false;
    gradient.point1 = Point<float>(0.f, 0.f);
    gradient.point2 = Point<float>(state.horizontal ? 0.f : slider.getWidth(), state.horizontal ? slider.getHeight() : 0);

    g.setGradientFill(gradient);
    g.setOpacity(0.5f);
    Rectangle<int> fillR(slider.getLocalBounds().reduced(2, 2));
    g.fillRect(state.horizontal ? fillR.removeFromLeft(start) : fillR.removeFromBottom(slider.getHeight() - start));

    Font* silkscreen = harness.graphics.getSilkscreen();
    g.setFont(*silkscreen);
    g.setOpacity(1.f);
    g.setColour(Colour::greyLevel(state.horizontal ? 0.6f : 0.65f));

    if (state.horizontal) {
        int textWidth = Util::getStringWidth(*silkscreen, slider.name);
        g.drawSingleLineText(slider.name, slider.getWidth() - textWidth - 4, slider.getHeight() / 2 + 3);
    } else {
        AffineTransform transform(AffineTransform::rotation(MathConstants<float>::halfPi)
                                      .translated(slider.getWidth() / 2 - 2, 5));
        Graphics::ScopedSaveState saved(g);
        g.addTransform(transform);
        g.drawSingleLineText(slider.name, 0, 0, Justification::left);
    }

    g.setColour(Colours::black);
    Rectangle<int> border(0, 0, slider.getWidth() - 1, slider.getHeight() - 1);
    harness.graphics.drawCorneredRectangle(g, border);

    if (state.feedback) {
        float currentValue = *state.feedback;
        g.setColour(currentValue > 1.f ? Colour(0.95f, 0.75f, 0.35f, 1.0f) : Colours::grey);
        float drawnValue = jlimit(0.f, 1.f, currentValue);

        if (state.horizontal) {
            float left = width * drawnValue + 0.5f;
            g.fillRect(left, 2.f, 2.f, float(height) - 4.f);
        } else {
            float top = (height - 1) * drawnValue + 1.5f;
            g.fillRect(2.f, height + 1 - top, float(width) - 4.f, 2.f);
        }
    }
}

template<class Paint>
Image cpuPaint(HSlider& slider, int scale, Paint&& paint) {
    Image image(Image::ARGB, slider.getWidth() * scale, slider.getHeight() * scale, true, SoftwareImageType());
    Graphics g(image);
    g.fillAll(Colour(0x71405267));
    g.addTransform(AffineTransform::scale(float(scale)));
    paint(g);
    return image;
}

void requireIdentical(const Image& actual, const Image& original) {
    Image::BitmapData actualBytes(actual, Image::BitmapData::readOnly);
    Image::BitmapData originalBytes(original, Image::BitmapData::readOnly);
    REQUIRE(actualBytes.pixelStride == originalBytes.pixelStride);
    REQUIRE(actual.getBounds() == original.getBounds());

    for (int row = 0; row < actual.getHeight(); ++row) {
        INFO("CPU bitmap row " << row);
        REQUIRE(std::memcmp(actualBytes.getLinePointer(row), originalBytes.getLinePointer(row),
                            std::size_t(actual.getWidth() * actualBytes.pixelStride)) == 0);
    }
}

void capture(const Image& image, const String& name) {
    const auto directory = SystemStats::getEnvironmentVariable("CYCLE_HSLIDER_ARTIFACT_DIR", {});
    if (directory.isEmpty()) {
        return;
    }

    File root(directory);
    REQUIRE(root.createDirectory().wasOk());
    auto stream = root.getChildFile(name + ".png").createOutputStream();
    REQUIRE(stream != nullptr);
    REQUIRE(PNGImageFormat().writeImageToStream(image, *stream));
}

}

TEST_CASE("HSlider CPU paint matches frozen original across its presentation states", "[cycle][hslider][presentation][baseline]") {
    PaintHarness harness;
    const std::array<Point<int>, 10> sizes {{
        { 64, 16 }, { 127, 17 }, { 203, 22 }, { 16, 64 }, { 17, 127 },
        { 22, 203 }, { 1, 1 }, { 3, 5 }, { 4, 4 }, { 7, 3 }
    }};
    const std::array<double, 6> values { 0.0, 0.001, 0.125, 0.5, 0.999, 1.0 };
    const std::array<std::optional<float>, 6> feedback { std::nullopt, -0.2f, 0.f, 0.375f, 1.f, 1.25f };
    const std::array<String, 3> labels { "TIME", "", "Long label beyond the slider" };
    int variant = 0;

    for (const auto size : sizes) {
        for (bool horizontal : { true, false }) {
            for (bool enabled : { true, false }) {
                for (double value : values) {
                    for (auto marker : feedback) {
                        // The original feedback draw asserts on negative cross-axis dimensions.
                        // Retain tiny-size coverage without asking JUCE to draw an invalid strip.
                        if (marker && (horizontal ? size.y : size.x) < 4) {
                            continue;
                        }

                        CAPTURE(variant, size.x, size.y, horizontal, enabled, value);
                        PaintSlider slider(&harness.repo, labels[variant % labels.size()], {}, horizontal);
                        slider.setSize(size.x, size.y);
                        slider.setRange(0.0, 1.0);
                        slider.setValue(value, dontSendNotification);
                        slider.setEnabled(enabled);
                        slider.setFeedback(marker);

                        if (variant % 3 == 1) {
                            slider.setColour(Colour(37, 139, 221).withAlpha(0.1f));
                        }

                        const int scale = variant % 4 == 0 ? 2 : 1;
                        const PaintState state { horizontal, marker };
                        const auto original = cpuPaint(slider, scale, [&](Graphics& g) {
                            originalFirst(slider, g, harness, horizontal);
                            originalSecond(slider, g, harness, state);
                        });
                        const auto actual = cpuPaint(slider, scale, [&](Graphics& g) { slider.paint(g); });
                        REQUIRE(slider.getSliderPosition() == originalPosition(slider, horizontal));
                        requireIdentical(actual, original);

                        if (variant % 36 == 0) {
                            capture(actual, "slider-" + String(variant));
                        }

                        ++variant;
                    }
                }
            }
        }
    }

    REQUIRE(variant == 1200);
}

TEST_CASE("HSlider retains maximum-relative position and its separate paint passes", "[cycle][hslider][presentation][baseline]") {
    PaintHarness harness;

    for (bool horizontal : { true, false }) {
        PaintSlider slider(&harness.repo, "RANGE", {}, horizontal);
        slider.setSize(91, 23);
        slider.setRange(-1.0, 2.0);
        slider.setFeedback(0.6f);

        for (double value : { -1.0, 0.0, 0.25, 1.0, 2.0 }) {
            slider.setValue(value, dontSendNotification);
            CAPTURE(horizontal, value);
            REQUIRE(slider.getSliderPosition() == originalPosition(slider, horizontal));

            for (bool first : { true, false }) {
                const auto original = cpuPaint(slider, 1, [&](Graphics& g) {
                    if (first) {
                        originalFirst(slider, g, harness, horizontal);
                    } else {
                        originalSecond(slider, g, harness, { horizontal, 0.6f });
                    }
                });
                const auto actual = cpuPaint(slider, 1, [&](Graphics& g) {
                    if (first) {
                        slider.paintFirst(g);
                    } else {
                        slider.paintSecond(g);
                    }
                });
                requireIdentical(actual, original);
            }
        }
    }
}
