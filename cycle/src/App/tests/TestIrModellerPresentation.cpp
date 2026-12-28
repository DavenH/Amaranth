#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Array/ScopedAlloc.h>
#include <Audio/CycleDsp/IrModel.h>
#include <UI/Panels/CurvePanelDrawing.h>
#include <UI/Presentation/CurvePresentation.h>

#include "../../Audio/Effects/IrModellerState.h"
#include "../../UI/Presentation/IrModellerPresentation.h"

namespace {

namespace Presentation = IrModellerPresentation;
namespace Controls = PanelControlsPresentation;

static_assert(IrModellerState::Length == 0);
static_assert(IrModellerState::Postamp == 1);
static_assert(IrModellerState::Highpass == 2);
static_assert(IrModellerState::parameterSize == 3);

}

TEST_CASE("IR controls retain the original two columns and height-dependent chooser reserve",
          "[cycle][ir-modeller][presentation][geometry]") {
    for (int height : { 180, 190, 191, 236, 360 }) {
        CAPTURE(height);
        const auto frame = Presentation::frame(64, height);
        REQUIRE(frame.bounds == juce::Rectangle<int>(0, 0, 64, height));
        REQUIRE(frame.enable == juce::Rectangle<int>(4, 5, 24, 27));
        REQUIRE(frame.zoomGroup == juce::Rectangle<int>(4, 38, 24, 51));
        REQUIRE(frame.waveGroup == juce::Rectangle<int>(36, 4, 24, 76));
        for (int index = 0; index < 2; ++index) {
            REQUIRE(frame.zoom[index] == juce::Rectangle<int>(4, 38 + 24 * index, 24, 24));
        }
        for (int index = 0; index < 3; ++index) {
            REQUIRE(frame.wave[index] == juce::Rectangle<int>(36, 4 + 24 * index, 24, 24));
            REQUIRE(frame.parameters[index] == juce::Rectangle<int>(4, 95 + 17 * index, 56, 13));
        }
        REQUIRE(frame.meshChooser == juce::Rectangle<int>(20, height > 190 ? 152 : 146, 24, 24));
        REQUIRE_FALSE(frame.zoomCollapsed);
        REQUIRE_FALSE(frame.waveCollapsed);
        REQUIRE(frame.outlines[0].bounds == juce::Rectangle<float>(3.5f, 4.5f, 25.f, 25.f));
        REQUIRE(frame.outlines[1].bounds == juce::Rectangle<float>(3.5f, 38.5f, 25.f, 49.f));
        REQUIRE(frame.outlines[2].bounds == juce::Rectangle<float>(35.5f, 4.5f, 25.f, 74.f));
        REQUIRE(frame.outlines[0].cornerRadius == 2.f);
        REQUIRE(frame.outlines[0].thickness == 1.f);
        REQUIRE(frame.outlines[0].ink == juce::Colour::greyLevel(0.02f));
    }

    const auto clipped = Presentation::frame(64, 90);
    REQUIRE(clipped.zoomGroup == juce::Rectangle<int>(4, 38, 24, 48));
    REQUIRE(clipped.zoomCollapsed);
    REQUIRE_FALSE(clipped.waveCollapsed);
    REQUIRE(clipped.parameters[0] == juce::Rectangle<int>(4, 86, 56, 0));

    struct ExpectedAction {
        Presentation::Action action;
        int x;
        int y;
        const char* hint;
    };
    const ExpectedAction actions[] {
        { Presentation::Action::Enable, 5, 5, "Enable Impulse Modeller" },
        { Presentation::Action::ZoomAttack, 6, 2, "Zoom to zero" },
        { Presentation::Action::ZoomFull, 6, 3, "Zoom out" },
        { Presentation::Action::LoadWave, 4, 5, "Load Audio Impulse (.wav)" },
        { Presentation::Action::UnloadWave, 3, 5, "Unload Audio Impulse" },
        { Presentation::Action::ModelWave, 5, 1, "Model Audio Impulse" }
    };
    for (const auto& expected : actions) {
        const auto spec = Presentation::action(expected.action);
        REQUIRE(spec.iconX == expected.x);
        REQUIRE(spec.iconY == expected.y);
        REQUIRE(juce::String(spec.hint) == expected.hint);
    }
}

TEST_CASE("Panel controls keep other panels' domains labels odd width expansion and clipping",
          "[cycle][ir-modeller][presentation][geometry]") {
    Controls::Spec spec;
    spec.leftItems = { { 26, 26 }, { 9, 27 } };
    spec.rightItems = { { 48, 30 } };
    spec.sliderCount = 2;
    spec.haveDomains = true;
    spec.drawLabel = true;
    spec.haveMeshSelector = true;
    const auto frame = Controls::frame(72, 240, spec);
    REQUIRE(frame.domainLabel == juce::Rectangle<int>(4, 4, 64, 8));
    REQUIRE(frame.domainCallout == juce::Rectangle<int>(9, 14, 60, 24));
    REQUIRE(frame.layerLabel == juce::Rectangle<int>(4, 52, 64, 11));
    REQUIRE(frame.domainCaptionBounds == juce::Rectangle<int>(4, 0, 64, 14));
    REQUIRE(frame.layerCaptionBounds == juce::Rectangle<int>(4, 38, 64, 25));
    REQUIRE(frame.leftItems[0] == juce::Rectangle<int>(3, 63, 26, 26));
    REQUIRE(frame.leftItems[1] == juce::Rectangle<int>(3, 89, 26, 9));
    REQUIRE(frame.rightItems[0] == juce::Rectangle<int>(41, 63, 30, 48));
    REQUIRE(frame.sliders[0] == juce::Rectangle<int>(4, 117, 64, 13));
    REQUIRE(frame.sliders[1] == juce::Rectangle<int>(4, 134, 64, 13));
    REQUIRE(frame.meshSelector == juce::Rectangle<int>(24, 157, 24, 24));

    spec.haveDomains = false;
    const auto ordinary = Controls::frame(72, 240, spec);
    REQUIRE(ordinary.layerLabel == juce::Rectangle<int>(4, 4, 64, 11));
    REQUIRE(ordinary.layerCaptionBounds == juce::Rectangle<int>(4, 0, 64, 15));
    spec.haveDomains = true;
    const auto clipped = Controls::frame(72, 80, spec);
    REQUIRE(clipped.leftItems[0] == juce::Rectangle<int>(3, 63, 26, 13));
    REQUIRE(clipped.leftItems[1] == juce::Rectangle<int>(3, 76, 26, 0));
    REQUIRE(clipped.rightItems[0] == juce::Rectangle<int>(41, 63, 30, 13));
    REQUIRE(clipped.sliders[0] == juce::Rectangle<int>(4, 76, 64, 0));
    REQUIRE(clipped.meshSelector == juce::Rectangle<int>(24, 76, 24, 0));
}

TEST_CASE("IR parameter presentation preserves mature formatters and owner reset values rather than DSP units",
          "[cycle][ir-modeller][presentation][formatting]") {
    struct ExpectedValue {
        double value;
        const char* length;
        const char* lengthConsole;
        const char* gain;
        const char* highpass;
    };
    const ExpectedValue values[] {
        { 0.0, "7", "49 samples", "-30", "0.0" },
        { 0.2, "8", "64 samples", "-18", "0.2" },
        { 0.5, "10", "100 samples", "0", "0.5" },
        { 0.8, "12", "144 samples", "18", "0.8" },
        { 1.0, "14", "196 samples", "30", "1.0" }
    };
    for (int width : { 36, 64, 300 }) {
        CAPTURE(width);
        auto length = Presentation::parameter(IrModellerState::Length, width);
        auto gain = Presentation::parameter(IrModellerState::Postamp, width);
        auto highpass = Presentation::parameter(IrModellerState::Highpass, width);
        REQUIRE(length.caption == "len");
        REQUIRE(length.hint == "Impulse Response Length");
        REQUIRE(gain.caption == "gain");
        REQUIRE(gain.hint == "Postamp");
        REQUIRE(highpass.caption == "hp");
        REQUIRE(highpass.hint == "Highpass filter");
        for (const auto& expected : values) {
            CAPTURE(expected.value);
            REQUIRE(length.displayText(expected.value) == expected.length);
            REQUIRE(length.consoleText(expected.value) == expected.lengthConsole);
            REQUIRE(gain.displayText(expected.value) == expected.gain);
            REQUIRE(gain.consoleText(expected.value) == juce::String(expected.gain) + " dB");
            REQUIRE(highpass.displayText(expected.value) == expected.highpass);
            REQUIRE(highpass.consoleText(expected.value) == expected.highpass);
        }
        REQUIRE(length.consoleText(IrModellerState::resetValue(IrModellerState::Length)) == "64 samples");
        REQUIRE(CycleDsp::irImpulseLength(IrModellerState::resetValue(IrModellerState::Length)) == 256);
        REQUIRE(IrModellerState::resetValue(IrModellerState::Postamp) == 0.0);
        REQUIRE(IrModellerState::resetValue(IrModellerState::Highpass) == 0.0);
        REQUIRE(gain.description(0.0) == "-30 dB - Postamp");
        REQUIRE(highpass.description(0.5) == "0.5 - Highpass filter");
    }
    for (int index : { -1, int(IrModellerState::parameterSize) }) {
        auto invalid = Presentation::parameter(index, 64);
        REQUIRE(invalid.caption.isEmpty());
        REQUIRE(invalid.description(0.5).isEmpty());
    }
}

TEST_CASE("IR ticks retain raw 64 sample commands the padded domain and original rounded k threshold",
          "[cycle][ir-modeller][presentation][ticks]") {
    const double rawCommand = CycleDsp::irImpulseLengthValue(64);
    REQUIRE(rawCommand < 0.0);
    const int rawLength = CycleDsp::irImpulseLength(rawCommand);
    REQUIRE(rawLength == 64);
    REQUIRE(Presentation::lengthTick(0.0625f, rawLength).text == "0");
    REQUIRE(Presentation::lengthTick(0.53125f, rawLength).text == "32");
    REQUIRE(Presentation::lengthTick(1.f, rawLength).text == "64");
    REQUIRE(Presentation::lengthTick(0.f, rawLength).samples == -4);
    REQUIRE(Presentation::lengthTick(1.9375f, rawLength).samples == 128);
    REQUIRE(Presentation::lengthTick(1.f, CycleDsp::irImpulseLength(0.0)).text == "128");

    struct ExpectedTick {
        float samples;
        const char* text;
    };
    const ExpectedTick ticks[] {
        { 0.f, "0" }, { 799.f, "799" }, { 800.f, "800" }, { 801.f, "1k" },
        { 1499.f, "1k" }, { 1500.f, "2k" }, { 16384.f, "16k" }
    };
    for (const auto& expected : ticks) {
        const float x = CycleDsp::irSampleDomainPosition(expected.samples / 16384.f);
        const auto tick = Presentation::lengthTick(x, 16384);
        REQUIRE(tick.domainX == x);
        REQUIRE(tick.samples == int(expected.samples));
        REQUIRE(tick.text == expected.text);
    }
}

TEST_CASE("IR style and zoom preserve zero pixel padding bipolar axes and the two existing zoom authorities",
          "[cycle][ir-modeller][presentation][viewport]") {
    const auto style = Presentation::style();
    const auto curve = Presentation::curve();
    REQUIRE(style.bipolar);
    REQUIRE(style.baseline == 0.5f);
    REQUIRE(style.domainPadding == 0.0625f);
    REQUIRE(curve.paddingLeft == 0);
    REQUIRE(curve.paddingRight == 0);
    REQUIRE(curve.verticalPadding == 0);
    REQUIRE(curve.grid.paddingLeft == 0.0625f);
    REQUIRE(curve.grid.paddingRight == 0.f);
    REQUIRE(curve.grid.paddingTop == 0.f);
    REQUIRE(curve.grid.paddingBottom == 0.f);
    REQUIRE_FALSE(curve.grid.timeRelevant);
    REQUIRE(curve.initialZoom.isIdentity());
    REQUIRE(curve.bipolar);
    REQUIRE(curve.colourA == Color(0.8f, 0.8f, 0.9f));
    REQUIRE(curve.colourB == curve.colourA);
    REQUIRE(curve.title == "IR Modeller");
    REQUIRE(curve.nameCorner == juce::Point<float>(-8.f, 5.f));
    REQUIRE(style.sampleColour == Color(0.7f, 0.3f, 0.5f, 0.3f));
    REQUIRE(style.impulseColour == Color(1.f, 0.62f, 0.7f, 0.75f));
    REQUIRE_FALSE(style.zoomAnchors.bottom);
    REQUIRE_FALSE(style.zoomAnchors.left);
    REQUIRE_FALSE(style.zoomAnchors.top);
    REQUIRE(style.zoomAnchors.centre);
    REQUIRE(style.zoomAnchors.right);

    const ZoomRect current(0.3f, 0.2f, 0.5f, 0.6f);
    const auto buttonAttack = Presentation::buttonZoom(current, Presentation::Action::ZoomAttack);
    REQUIRE(buttonAttack == ZoomRect(0.f, 0.2f, 0.1f, 0.6f));
    REQUIRE(Presentation::buttonZoom(buttonAttack, Presentation::Action::ZoomAttack).w == Catch::Approx(0.02f));
    REQUIRE(Presentation::buttonZoom(current, Presentation::Action::ZoomFull).isIdentity());
    REQUIRE(Presentation::domainZoom(current, Presentation::Action::ZoomAttack)
            == ZoomRect(0.0625f, 0.2f, 0.1f, 0.6f));
    REQUIRE(Presentation::domainZoom(current, Presentation::Action::ZoomFull)
            == ZoomRect(0.f, 0.2f, 1.f, 0.6f));
}

TEST_CASE("IR sample overlay retains next-power-of-two x axes raw amplitude and pre-unpolarized alpha",
          "[cycle][ir-modeller][presentation][sample]") {
    std::array<float, 6> raw { -2.f, -1.f, 0.f, 0.5f, 1.f, 2.f };
    const auto original = raw;
    ScopedAlloc<float> memory(3 * int(raw.size()));
    BufferXY domain { memory.place(raw.size()), memory.place(raw.size()) };
    const auto alpha = memory.place(raw.size());
    Presentation::prepareSampleOverlay(Buffer<float>(raw.data(), raw.size()), domain, alpha);
    REQUIRE(raw == original);

    const float expectedY[] { -0.5f, 0.f, 0.5f, 0.75f, 1.f, 1.5f };
    const float expectedAlpha[] { 0.f, 0.075f, 0.15f, 0.1125f, 0.075f, 0.f };
    for (int index = 0; index < int(raw.size()); ++index) {
        CAPTURE(index);
        REQUIRE(domain.x[index] == Catch::Approx(0.0625f + index * 0.1171875f));
        REQUIRE(domain.y[index] == Catch::Approx(expectedY[index]));
        REQUIRE(alpha[index] == Catch::Approx(expectedAlpha[index]));
    }

    const ViewportGeometry::Bounds bounds { 640, 100 };
    const auto style = Presentation::style();
    ViewportGeometry::scaleX(domain.x, bounds, {});
    ViewportGeometry::scaleY(domain.y, bounds, {});
    REQUIRE(domain.x.front() == 40.f);
    REQUIRE(domain.x.back() == 415.f);
    REQUIRE(domain.y[1] == 100.f);
    REQUIRE(domain.y[2] == 50.f);
    REQUIRE(domain.y[4] == 0.f);
    const auto product = CurvePresentation::colouredCurve(domain, alpha, bounds.width,
            ViewportGeometry::scaleY(style.baseline, bounds, {}), style.bipolar,
            style.sampleColour, style.sampleColour);
    REQUIRE(product.baseY == 50.f);
    REQUIRE(product.baseAlpha == Catch::Approx(0.06f));
    REQUIRE_FALSE(product.positions.empty());

    for (int size : { 1, 64, 65 }) {
        CAPTURE(size);
        ScopedAlloc<float> samples(size);
        samples.set(0.5f);
        ScopedAlloc<float> overlayMemory(3 * size);
        BufferXY points { overlayMemory.place(size), overlayMemory.place(size) };
        const auto opacity = overlayMemory.place(size);
        Presentation::prepareSampleOverlay(samples, points, opacity);
        const int denominator = size == 65 ? 128 : size;
        REQUIRE(points.x.front() == 0.0625f);
        REQUIRE(points.x.back() == Catch::Approx(0.0625f + (size - 1) * 0.9375f / denominator));
        REQUIRE(points.y.front() == 0.75f);
        REQUIRE(opacity.front() == Catch::Approx(0.1125f));
    }
    BufferXY empty;
    Presentation::prepareSampleOverlay({}, empty, {});
}

TEST_CASE("IR layers reuse original numeric masks boundary and border without clamping or alpha changes",
          "[cycle][ir-modeller][presentation][bounds]") {
    struct View {
        ViewportGeometry::Bounds bounds;
        ZoomRect zoom;
        float paddingX;
    };
    const View views[] {
        { { 640, 100 }, {}, 40.f },
        { { 647, 91 }, { 0.f, 0.2f, 0.5f, 0.6f }, 80.f },
        { { 647, 91 }, { 0.1f, 0.2f, 0.5f, 0.6f }, -48.f },
        { { 640, 50 }, { -1.f, 0.2f, 0.5f, 0.6f }, 1360.f }
    };
    const auto presentation = Presentation::curve();
    REQUIRE(presentation.layers != nullptr);
    for (const auto& view : views) {
        CAPTURE(view.bounds.width, view.bounds.height, view.paddingX);
        const auto product = CurvePanelDrawing::impulseResponseBounds(view.bounds.height,
                presentation.grid.paddingLeft, [&view](float x) {
                    return int(ViewportGeometry::scaleX(x, view.bounds, view.zoom));
                });
        const auto layers = presentation.layers(view.bounds, view.zoom, presentation.grid);
        REQUIRE(layers.underlayFills.empty());
        REQUIRE(layers.underlayLines.empty());
        REQUIRE(layers.foreground.fills.empty());
        REQUIRE(layers.foreground.overlays.empty());
        REQUIRE(layers.foreground.lines.size() == 4);

        const float height = float(view.bounds.height);
        for (const auto* region : { &product.masks[0], &product.border }) {
            REQUIRE(region->x1 == 0.f);
            REQUIRE(region->y1 == height);
            REQUIRE(region->x2 == view.paddingX);
            REQUIRE(region->y2 == 0.f);
        }
        const Color maskColour(0.1f, 0.1f, 0.1f, 0.5f);
        const Color borderColour(0.3f, 0.3f, 0.3f, 0.5f);
        REQUIRE(product.masks[0].colour == maskColour);

        REQUIRE(product.border.colour == borderColour);
        for (const auto* line : { &product.paddingLine }) {
            REQUIRE(line->x1 == view.paddingX);
            REQUIRE(line->y1 == height);
            REQUIRE(line->x2 == view.paddingX);
            REQUIRE(line->y2 == 0.f);
            REQUIRE(line->colour == Color(0.2f, 0.2f, 0.2f, 1.f));
        }
        const std::array<ViewportPresentation::Line, 4> border {{
            { 0.f, height, view.paddingX, height, borderColour },
            { view.paddingX, height, view.paddingX, 0.f, borderColour },
            { view.paddingX, 0.f, 0.f, 0.f, borderColour },
            { 0.f, 0.f, 0.f, height, borderColour }
        }};
        for (std::size_t index = 0; index < border.size(); ++index) {
            const auto& line = layers.foreground.lines[index];
            REQUIRE(line.x1 == border[index].x1);
            REQUIRE(line.y1 == border[index].y1);
            REQUIRE(line.x2 == border[index].x2);
            REQUIRE(line.y2 == border[index].y2);
            REQUIRE(line.colour == border[index].colour);
        }
    }
}

TEST_CASE("IR pointer coordinates retain the original padded sample domain and bipolar decibel feedback",
          "[cycle][ir-modeller][presentation][authoring-feedback]") {
    REQUIRE(Presentation::pointerCoordinates(0.0625f, 0.5f, 0.0625, 1024)
            == juce::String(L"smp: 0, \t-\u221edB"));
    REQUIRE(Presentation::pointerCoordinates(1.f, 1.f, 0.0625, 1024) == "smp: 1024, 0.00 dB");
    REQUIRE(Presentation::pointerCoordinates(0.f, 0.f, 0.0625, 1024) == "smp: -68, 0.00 dB");
    REQUIRE(Presentation::pointerCoordinates(0.5f, 0.25f, 0.0625, 1024) == "smp: 477, -6.00 dB");
    REQUIRE(Presentation::pointerCoordinates(0.5f, 0.75f, 0.0625, 1024) == "smp: 477, -6.00 dB");
    REQUIRE(Presentation::pointerCoordinates(0.5f, 1.25f, 0.0625, 1024) == "smp: 477, 3.51 dB");
    REQUIRE(Presentation::pointerCoordinates(0.5f, -0.25f, 0.0625, 1024) == "smp: 477, 3.51 dB");
    REQUIRE(Presentation::pointerCoordinates(0.0625f, 0x1.000002p-1f, 0.0625, 1024)
            == "smp: 0, -138.00 dB");
    REQUIRE(Presentation::pointerCoordinates(0.0625f, 0x1.fffffep-2f, 0.0625, 1024)
            == "smp: 0, -144.00 dB");
}

TEST_CASE("IR pointer sample boundaries retain double padding then float multiplication and truncation",
          "[cycle][ir-modeller][presentation][authoring-feedback][precision]") {
    // Either changed rounding order yields one sample less for these inputs.
    REQUIRE(Presentation::pointerCoordinates(0.12109375f, 0.75f, 0.1, 128) == "smp: 3, -6.00 dB");
    REQUIRE(Presentation::pointerCoordinates(0.103515625f, 0.75f, 0.1, 1024) == "smp: 4, -6.00 dB");
    // Widening the stored float multiplication yields 4 before truncation.
    REQUIRE(Presentation::pointerCoordinates(0.0655517578125f, 0.75f, 0.0625, 1536)
            == "smp: 5, -6.00 dB");
}
