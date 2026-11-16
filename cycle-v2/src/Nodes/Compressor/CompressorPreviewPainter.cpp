#include "Nodes/Compressor/CompressorPreviewPainter.h"

#include "Graph/NodeParameterMap.h"
#include "UI/Preview/EffectPlotPalette.h"

namespace CycleV2 {

void paintCompressorTransfer(Graphics& graphics, Rectangle<float> area, const Node& node) {
    const NodeParameterMap parameters(node);
    const bool enabled = parameters.boolValue("enabled", true);
    const float threshold = parameters.floatValue("threshold", -18.f);
    const float ratio = parameters.floatValue("ratio", 4.f);
    const float makeup = parameters.floatValue("makeup", 0.f);
    const bool labels = area.getWidth() >= 260.f;
    graphics.setColour(EffectPlotPalette::insetBackground);
    graphics.fillRoundedRectangle(area, 6.f);
    const auto plot = labels ? area.reduced(34.f, 26.f).withTrimmedBottom(12.f) : area.reduced(7.f);
    const auto x = [plot](float db) { return plot.getX() + (db + 60.f) / 60.f * plot.getWidth(); };
    const auto y = [plot](float db) { return plot.getBottom() - (db + 60.f) / 60.f * plot.getHeight(); };
    graphics.setFont(FontOptions(11.f));
    for (int db = -60; db <= 0; db += 12) {
        graphics.setColour(EffectPlotPalette::grid.withAlpha(0.22f));
        graphics.drawVerticalLine(roundToInt(x((float) db)), plot.getY(), plot.getBottom());
        graphics.drawHorizontalLine(roundToInt(y((float) db)), plot.getX(), plot.getRight());
        if (labels) {
            graphics.setColour(EffectPlotPalette::label);
            graphics.drawText(String(db), area.getX() + 1.f, y((float) db) - 7.f,
                    27.f, 14.f, Justification::centredRight);
            graphics.drawText(String(db), x((float) db) - 14.f, plot.getBottom() + 5.f,
                    28.f, 14.f, Justification::centred);
        }
    }
    graphics.setColour(EffectPlotPalette::grid.withAlpha(0.6f));
    graphics.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.f);
    {
        const Graphics::ScopedSaveState saved(graphics);
        graphics.reduceClipRegion(plot.expanded(1.f).toNearestInt());
        Path curve;
        curve.startNewSubPath(x(-60.f), y(-60.f + makeup));
        curve.lineTo(x(threshold), y(threshold + makeup));
        curve.lineTo(x(0.f), y(threshold - threshold / ratio + makeup));
        graphics.setColour(EffectPlotPalette::forEnabledState(EffectPlotPalette::accent, enabled));
        graphics.strokePath(curve, PathStrokeType(labels ? 2.5f : 1.7f));
        graphics.fillEllipse(x(threshold) - 3.f, y(threshold + makeup) - 3.f, 6.f, 6.f);
    }
    if (labels) {
        graphics.setColour(EffectPlotPalette::label);
        graphics.drawText("OUTPUT dB", area.getX() + 12.f, area.getY() + 7.f, 70.f, 14.f, Justification::left);
        graphics.drawText("INPUT dB", plot.getRight() - 65.f, plot.getBottom() + 21.f,
                65.f, 14.f, Justification::right);
    }
}

}
