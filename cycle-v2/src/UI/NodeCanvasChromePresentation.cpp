#include "UI/NodeCanvasPresentation.h"
#include "UI/ExplanationEditor.h"

#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/CanvasUtilityDock.h"
#include <UI/HeadingFont.h>

namespace CycleV2 {

void NodeCanvasPresentation::paintLegend(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    struct LegendEntry {
        PortDomain domain;
        const char* label;
    };
    const LegendEntry entries[] = {
            { PortDomain::TimeSignal, "Time" },
            { PortDomain::SpectralMagnitudeSignal, "Magnitude" },
            { PortDomain::SpectralPhaseSignal, "Phase" },
            { PortDomain::ControlSignal, "Control" }
    };
    constexpr int entryCount = 4;
    const Rectangle<float> legend = CanvasUtilityDock::layout(
            frame.utilityBounds).legend;
    if (legend.isEmpty()) {
        return;
    }
    Graphics::ScopedSaveState scopedState(graphics);
    graphics.reduceClipRegion(legend.toNearestInt());
    graphics.setFont(FontOptions(CanvasChromeMetrics::legendFontSize));

    const Font font { FontOptions(CanvasChromeMetrics::legendFontSize) };
    float totalWidth = 0.f;
    for (const auto& entry : entries) {
        totalWidth += CanvasChromeMetrics::legendLineLength + CanvasChromeMetrics::legendTextGap
                + font.getStringWidthFloat(entry.label);
    }
    constexpr float entryGap = 16.f;
    totalWidth += entryGap * (entryCount - 1);
    const auto strip = legend.withLeft(legend.getRight() - totalWidth - 12.f).reduced(0.f, 3.f);
    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.88f));
    graphics.fillRoundedRectangle(strip, 4.f);
    float x = strip.getX() + 6.f;
    const float y = legend.getCentreY();
    for (const auto& entry : entries) {
        graphics.setColour(colourForDomain(entry.domain).withAlpha(0.90f));
        graphics.drawLine(x, y, x + CanvasChromeMetrics::legendLineLength, y,
                CanvasChromeMetrics::legendLineWidth);
        x += CanvasChromeMetrics::legendLineLength + CanvasChromeMetrics::legendTextGap;
        const float width = font.getStringWidthFloat(entry.label);
        graphics.setColour(CanvasChromePalette::mutedText);
        graphics.drawText(entry.label, Rectangle<float>(x, legend.getY(), width, legend.getHeight()),
                Justification::centredLeft);
        x += width + entryGap;
    }
}

String NodeCanvasPresentation::canvasStatusText(
        const String& statusMessage,
        const String& hoverText) {
    return (hoverText.isNotEmpty() ? hoverText : statusMessage)
            .replaceCharacters("\r\n\t", "   ").trim();
}

String NodeCanvasPresentation::controlHelpText(Component* hovered, const Component& scope) {
    if (hovered == nullptr || (&scope != hovered && !scope.isParentOf(hovered))
            || hovered->isCurrentlyBlockedByAnotherModalComponent()) {
        return {};
    }
    for (auto* component = hovered; component != nullptr; component = component->getParentComponent()) {
        if (auto* client = dynamic_cast<TooltipClient*>(component)) {
            const String text = client->getTooltip();
            if (text.isNotEmpty()) {
                return text;
            }
        }
        if (component == &scope) {
            break;
        }
    }
    return {};
}

void NodeCanvasPresentation::paintStatus(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    const auto status = CanvasUtilityDock::layout(frame.utilityBounds).status;
    graphics.setColour(CanvasChromePalette::dockSurface);
    graphics.fillRect(status.toNearestInt());
    const auto textBounds = status.withTrimmedLeft((float) ExplanationBadge::presetButtonWidth + 8.f);
    graphics.setFont(FontOptions(CanvasChromeMetrics::sectionTitleFontSize));
    graphics.setColour(CanvasChromePalette::text.withAlpha(0.8f));
    graphics.drawText(canvasStatusText(frame.statusMessage, frame.hoverText), textBounds,
            Justification::centredLeft, true);
}

void NodeCanvasPresentation::paintPalette(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    const auto& palette = frame.palette;
    const auto row = palette.workspaceBounds();
    graphics.setColour(CanvasChromePalette::dockSurface);
    graphics.fillRect(row);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(roundToInt(row.getBottom()) - 1, row.getX(), row.getRight());
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.setFont(Amaranth::headingFont(12.f));
    graphics.drawText("NODES", row.withWidth(65.f), Justification::centred);
    graphics.setFont(Amaranth::headingFont(row.getWidth() < 480.f ? 12.5f : 13.5f));
    for (int i = 0; i < palette.sectionCount(); ++i) {
        auto item = palette.groupBounds(i);
        if (palette.activeSection() == i) {
            graphics.setColour(CanvasChromePalette::raisedSurface);
            graphics.fillRoundedRectangle(item, 4.f);
        }
        graphics.setColour(CanvasChromePalette::text);
        auto label = item.withTrimmedRight(12.f);
        graphics.drawText(palette.section(i).title, label, Justification::centred);
        const auto centre = item.getCentre().translated(
                GlyphArrangement::getStringWidth(graphics.getCurrentFont(), palette.section(i).title) * 0.5f + 3.f, 0.f);
        Path arrow;
        arrow.startNewSubPath(centre.translated(-3.f, -1.f));
        arrow.lineTo(centre.translated(0.f, 2.f));
        arrow.lineTo(centre.translated(3.f, -1.f));
        graphics.setColour(CanvasChromePalette::mutedText);
        graphics.strokePath(arrow, PathStrokeType(1.25f));
    }
}

}
