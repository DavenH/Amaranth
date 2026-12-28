#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <UI/Panels/CommonGL.h>
#include <UI/Panels/CurvePanelDrawing.h>
#include <UI/Presentation/GuideCurveBackgroundPresentation.h>
#include <UI/Presentation/ViewportGeometry.h>

namespace {

enum class Kind { Fill, Line, DisableSmoothing, EnableSmoothing };

struct Command {
    Kind kind;
    std::array<float, 4> coordinates {};
    Color colour;
    bool scaled {};
};

class Recorder final : public CommonGL {
public:
    Recorder() : CommonGL(nullptr) {}

    void setCurrentColour(const Color& colour) override { current = colour; }
    void setCurrentColour(float red, float green, float blue) override { current = Color(red, green, blue); }
    void setCurrentColour(float red, float green, float blue, float alpha) override { current = Color(red, green, blue, alpha); }
    void fillRect(float x1, float y1, float x2, float y2, bool scale) override {
        commands.push_back({ Kind::Fill, { x1, y1, x2, y2 }, current, scale });
    }
    void drawLine(float x1, float y1, float x2, float y2, bool scale) override {
        commands.push_back({ Kind::Line, { x1, y1, x2, y2 }, current, scale });
    }
    void disableSmoothing() override { commands.push_back({ Kind::DisableSmoothing }); }
    void enableSmoothing() override { commands.push_back({ Kind::EnableSmoothing }); }

    Color current;
    std::vector<Command> commands;
};

// Frozen drawGuideBackground recipe, before its numeric extraction. Preserve the
// integer margins and unsmoothed lines followed by the three world-space bands.
void original(CurvePanelDrawing::Canvas& canvas, const CurvePanelDrawing::GuideView& view) {
    const int left = canvas.scaleX(view.padding);
    const int right = canvas.scaleX(1.f - view.padding);
    canvas.gfx.setCurrentColour(0.085f, 0.085f, 0.085f, 1.f);
    canvas.gfx.fillRect(0, canvas.height, left, 0, false);
    canvas.gfx.fillRect(canvas.width, canvas.height, right, 0, false);
    canvas.gfx.disableSmoothing();
    canvas.gfx.setCurrentColour(0.2f, 0.2f, 0.2f, 0.5f);
    canvas.gfx.drawLine(left, canvas.height, left, 0, false);
    canvas.gfx.drawLine(right, canvas.height, right, 0, false);
    canvas.gfx.enableSmoothing();
    const float edge = 1.f - view.padding;
    const float size = 1.f - 2.f * view.padding;
    canvas.gfx.setCurrentColour(0.7f, 0.55f, 0.18f, 0.17f);
    canvas.gfx.fillRect(view.padding, 0.5f + 0.5f * view.noise,
            edge, 0.5f - 0.5f * view.noise, true);
    canvas.gfx.setCurrentColour(0.7f, 0.08f, 0.5f, 0.17f);
    canvas.gfx.fillRect(view.padding, 0.5f + 0.5f * view.dcOffset,
            edge, 0.5f - 0.5f * view.dcOffset, true);
    canvas.gfx.setCurrentColour(0.3f, 0.6f, 0.9f, 0.17f);
    canvas.gfx.fillRect(0.5f - 0.5f * size * view.phase, 0.f,
            0.5f + 0.5f * size * view.phase, 1.f, true);
}

}

TEST_CASE("Guide background numeric extraction preserves original integer margins world bands and smoothing order",
          "[guide-curve][background][presentation][original]") {
    const std::array<GuideCurveBackgroundPresentation::View, 3> views {{
        { 0.05f, 0.f, 0.f, 0.f }, { 0.05f, 0.1225f, 0.4225f, 0.7225f }, { 0.05f, 1.f, 1.f, 1.f }
    }};
    const std::array<ViewportGeometry::Bounds, 2> extents {{ { 597, 193, 3, 3, 2 }, { 371, 127 } }};
    const std::array<ZoomRect, 2> zooms {{ { 0.025f, 0.f, 0.95f, 1.f }, { 0.113f, 0.23f, 0.377f, 0.65f } }};
    for (const auto& extent : extents) {
        for (const auto& zoom : zooms) {
            for (const auto& view : views) {
                CAPTURE(extent.width, extent.height, zoom.x, zoom.w, view.noise, view.dcOffset, view.phase);
                const auto scaleX = [&](float world) { return int(ViewportGeometry::scaleX(world, extent, zoom)); };
                const auto scaleY = [&](float world) { return int(ViewportGeometry::scaleY(world, extent, zoom)); };
                Recorder before;
                Recorder after;
                CurvePanelDrawing::Canvas oldCanvas { before, extent.width, extent.height, scaleX, scaleY };
                CurvePanelDrawing::Canvas newCanvas { after, extent.width, extent.height, scaleX, scaleY };
                original(oldCanvas, view);
                CurvePanelDrawing::drawGuideBackground(newCanvas, view);
                REQUIRE(after.commands.size() == before.commands.size());
                for (std::size_t index = 0; index < before.commands.size(); ++index) {
                    CAPTURE(index);
                    const auto& expected = before.commands[index];
                    const auto& actual = after.commands[index];
                    REQUIRE(actual.kind == expected.kind);
                    if (actual.kind == Kind::Fill || actual.kind == Kind::Line) {
                        REQUIRE(actual.coordinates == expected.coordinates);
                        REQUIRE(actual.colour == expected.colour);
                        REQUIRE(actual.scaled == expected.scaled);
                    }
                }
            }
        }
    }
}
