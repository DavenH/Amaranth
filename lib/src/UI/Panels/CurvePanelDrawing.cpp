#include "CurvePanelDrawing.h"

#include "CommonGfx.h"

namespace CurvePanelDrawing {

WaveshaperBounds waveshaperBounds(int width, int height, float padding,
        const std::function<int(float)>& scaleX, const std::function<int(float)>& scaleY) {
    const float innerRight = float(scaleX(1.f - padding));
    const float innerLeft = float(scaleX(padding));
    const float low = float(scaleY(1.f - padding));
    const float high = float(scaleY(padding));
    const Color mask(0.1f, 0.1f, 0.1f, 0.5f);
    WaveshaperBounds result;
    result.masks = {{
        { innerLeft, float(height), innerRight, high, mask },
        { innerLeft, 0, innerRight, low, mask },
        { 0, float(height), innerLeft, 0, mask },
        { float(width), float(height), innerRight, 0, mask }
    }};
    result.border = { innerLeft, high, innerRight, low, Color(0.3f, 0.3f, 0.3f, 0.5f) };
    return result;
}

void drawWaveshaperBounds(Canvas& canvas, float padding) {
    const auto bounds = waveshaperBounds(canvas.width, canvas.height, padding, canvas.scaleX, canvas.scaleY);
    for (const auto& mask : bounds.masks) {
        canvas.gfx.setCurrentColour(mask.colour);
        canvas.gfx.fillRect(mask.x1, mask.y1, mask.x2, mask.y2, false);
    }
    const auto& border = bounds.border;
    canvas.gfx.disableSmoothing();
    canvas.gfx.setCurrentLineWidth(1.f);
    canvas.gfx.setCurrentColour(border.colour);
    canvas.gfx.drawRect(border.x1, border.y1, border.x2, border.y2, false);
    canvas.gfx.enableSmoothing();
}

void drawGuideBackground(Canvas& canvas, const GuideView& view) {
    const auto frame = GuideCurveBackgroundPresentation::frame(canvas.width, canvas.height, view, canvas.scaleX);
    for (const auto& margin : frame.margins) {
        canvas.gfx.setCurrentColour(margin.colour);
        canvas.gfx.fillRect(margin.x1, margin.y1, margin.x2, margin.y2, false);
    }
    canvas.gfx.disableSmoothing();
    for (const auto& boundary : frame.boundaries) {
        canvas.gfx.setCurrentColour(boundary.colour);
        canvas.gfx.drawLine(boundary.x1, boundary.y1, boundary.x2, boundary.y2, false);
    }
    canvas.gfx.enableSmoothing();
    for (const auto& band : frame.bands) {
        canvas.gfx.setCurrentColour(band.colour);
        canvas.gfx.fillRect(band.x1, band.y1, band.x2, band.y2, true);
    }
}

ImpulseResponseBounds impulseResponseBounds(int height, float padding,
        const std::function<int(float)>& scaleX) {
    const float innerLeft = float(scaleX(padding));
    ImpulseResponseBounds result;
    result.masks = {{ { 0.f, float(height), innerLeft, 0.f, Color(0.1f, 0.1f, 0.1f, 0.5f) } }};
    result.paddingLine = { innerLeft, float(height), innerLeft, 0.f, Color(0.2f, 0.2f, 0.2f) };
    result.border = { 0.f, float(height), innerLeft, 0.f, Color(0.3f, 0.3f, 0.3f, 0.5f) };
    return result;
}

void drawImpulseResponseBackground(Canvas& canvas, float padding) {
    const auto bounds = impulseResponseBounds(canvas.height, padding, canvas.scaleX);
    for (const auto& mask : bounds.masks) {
        canvas.gfx.setCurrentColour(mask.colour);
        canvas.gfx.fillRect(mask.x1, mask.y1, mask.x2, mask.y2, false);
    }
    const auto& line = bounds.paddingLine;
    canvas.gfx.disableSmoothing();
    canvas.gfx.setCurrentColour(line.colour);
    canvas.gfx.drawLine(line.x1, line.y1, line.x2, line.y2, false);
    canvas.gfx.enableSmoothing();
}

void drawImpulseResponseBounds(Canvas& canvas, float padding) {
    const auto bounds = impulseResponseBounds(canvas.height, padding, canvas.scaleX);
    const auto& border = bounds.border;
    canvas.gfx.setCurrentColour(border.colour);
    canvas.gfx.drawRect(border.x1, border.y1, border.x2, border.y2, false);
}

}
