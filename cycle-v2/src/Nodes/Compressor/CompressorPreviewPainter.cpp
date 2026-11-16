#include "Nodes/Compressor/CompressorPreviewPainter.h"

#include "Graph/NodeParameterMap.h"
#include "UI/Preview/EffectPlotPalette.h"

namespace CycleV2 {

namespace {

const Colour responseColour { 0xffedc78f };
const Colour reductionColour { 0xffb97a45 };

struct TransferPlot {
    Rectangle<float> bounds;
    float threshold;
    float ratio;
    float makeup;

    Point<float> point(float input, float output) const {
        return {
                bounds.getX() + (input + 60.f) / 60.f * bounds.getWidth(),
                bounds.getBottom() - (output + 60.f) / 60.f * bounds.getHeight()
        };
    }

    Point<float> knee() const { return point(threshold, threshold + makeup); }
    Point<float> end() const { return point(0.f, threshold - threshold / ratio + makeup); }

    Path response() const {
        Path path;
        path.startNewSubPath(point(-60.f, -60.f + makeup));
        path.lineTo(knee());
        path.lineTo(end());
        return path;
    }
};

void paintGrid(Graphics& graphics, const TransferPlot& plot, bool enabled, bool labels) {
    graphics.setFont(FontOptions(10.f));
    for (int db = -60; db <= 0; db += 12) {
        const auto point = plot.point((float) db, (float) db);
        graphics.setColour(EffectPlotPalette::forEnabledState(
                EffectPlotPalette::grid.withAlpha(db == 0 ? 0.28f : 0.13f), enabled));
        graphics.drawVerticalLine(roundToInt(point.x), plot.bounds.getY(), plot.bounds.getBottom());
        graphics.drawHorizontalLine(roundToInt(point.y), plot.bounds.getX(), plot.bounds.getRight());
        if (labels) {
            graphics.setColour(EffectPlotPalette::forEnabledState(
                    EffectPlotPalette::label.withAlpha(0.76f), enabled));
            graphics.drawText(String(db), plot.bounds.getX() - 29.f, point.y - 7.f,
                    22.f, 14.f, Justification::centredRight);
            graphics.drawText(String(db), point.x - 14.f, plot.bounds.getBottom() + 5.f,
                    28.f, 14.f, Justification::centred);
        }
    }
}

void paintResponseFill(Graphics& graphics, const TransferPlot& plot, Colour colour) {
    Path fill = plot.response();
    fill.lineTo(plot.bounds.getBottomRight());
    fill.lineTo(plot.bounds.getBottomLeft());
    fill.closeSubPath();
    graphics.setGradientFill(ColourGradient(
            colour.withAlpha(0.22f), plot.bounds.getTopRight(),
            colour.withAlpha(0.01f), plot.bounds.getBottomRight(), false));
    graphics.fillPath(fill);
}

void paintReduction(Graphics& graphics, const TransferPlot& plot, Colour colour) {
    Path reduction;
    reduction.startNewSubPath(plot.knee());
    reduction.lineTo(plot.point(0.f, plot.makeup));
    reduction.lineTo(plot.end());
    reduction.closeSubPath();
    graphics.setGradientFill(ColourGradient(
            colour.withAlpha(0.02f), plot.knee(),
            colour.withAlpha(0.28f), plot.bounds.getTopRight(), false));
    graphics.fillPath(reduction);

    const Graphics::ScopedSaveState saved(graphics);
    graphics.reduceClipRegion(reduction);
    graphics.setColour(colour.withAlpha(0.16f));
    for (float x = plot.bounds.getX(); x < plot.bounds.getRight(); x += 8.f) {
        graphics.drawVerticalLine(roundToInt(x), plot.bounds.getY(), plot.bounds.getBottom());
    }
}

void paintResponse(Graphics& graphics, const TransferPlot& plot, bool enabled, bool labels) {
    const auto response = EffectPlotPalette::forEnabledState(responseColour, enabled);
    const auto reduction = EffectPlotPalette::forEnabledState(reductionColour, enabled);
    const Graphics::ScopedSaveState saved(graphics);
    graphics.reduceClipRegion(plot.bounds.expanded(1.f).toNearestInt());
    paintResponseFill(graphics, plot, response);
    paintReduction(graphics, plot, reduction);

    const float dash[] { 3.f, 4.f };
    graphics.setColour(EffectPlotPalette::forEnabledState(
            EffectPlotPalette::label.withAlpha(0.36f), enabled));
    graphics.drawDashedLine(Line<float>(plot.point(-60.f, -60.f + plot.makeup),
            plot.point(0.f, plot.makeup)), dash, 2, 1.f);
    graphics.setColour(response.withAlpha(0.08f));
    graphics.strokePath(plot.response(), PathStrokeType(labels ? 7.f : 4.f));
    graphics.setColour(response);
    graphics.strokePath(plot.response(), PathStrokeType(labels ? 2.f : 1.5f));
    if (labels) {
        const auto marker = Rectangle<float>(7.f, 7.f).withCentre(plot.knee());
        graphics.setColour(EffectPlotPalette::background);
        graphics.fillEllipse(marker);
        graphics.setColour(response);
        graphics.drawEllipse(marker, 1.5f);
    }
}

}

void paintCompressorTransfer(Graphics& graphics, Rectangle<float> area, const Node& node) {
    const NodeParameterMap parameters(node);
    const bool enabled = parameters.boolValue("enabled", true);
    const bool labels = area.getWidth() >= 260.f;
    const TransferPlot plot {
            labels ? area.reduced(34.f, 26.f).withTrimmedBottom(12.f) : area.reduced(7.f),
            parameters.floatValue("threshold", -18.f),
            parameters.floatValue("ratio", 4.f),
            parameters.floatValue("makeup", 0.f)
    };
    graphics.setColour(EffectPlotPalette::forEnabledState(EffectPlotPalette::background, enabled));
    graphics.fillRoundedRectangle(area, 6.f);
    paintGrid(graphics, plot, enabled, labels);
    paintResponse(graphics, plot, enabled, labels);
    if (labels) {
        graphics.setColour(EffectPlotPalette::forEnabledState(EffectPlotPalette::label, enabled));
        graphics.setFont(FontOptions(10.f));
        graphics.drawText("OUTPUT dB", area.getX() + 12.f, area.getY() + 7.f,
                70.f, 14.f, Justification::left);
        graphics.drawText("INPUT dB", plot.bounds.getRight() - 65.f, plot.bounds.getBottom() + 21.f,
                65.f, 14.f, Justification::right);
    }
}

}
