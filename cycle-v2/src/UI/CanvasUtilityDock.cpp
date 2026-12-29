#include "UI/CanvasUtilityDock.h"

namespace CycleV2 {

CanvasUtilityDockLayout CanvasUtilityDock::layout(
        juce::Rectangle<float> contentBounds) {
    CanvasUtilityDockLayout result;
    if (contentBounds.isEmpty()) {
        return result;
    }

    result.keyboard = contentBounds.withHeight(
            juce::jmin(preferredKeyboardHeight, contentBounds.getHeight()));
    result.footer = contentBounds.withTop(juce::jmax(result.keyboard.getBottom(),
            contentBounds.getBottom() - footerHeight));
    auto line = result.footer.reduced(margin, 1.f);
    auto graph = contentBounds.withTop(result.keyboard.getBottom()).withBottom(result.footer.getY());
    graph = graph.reduced(margin, 0.f);
    result.legend = graph.removeFromBottom(preferredLegendHeight).removeFromRight(preferredLegendWidth);

    // Keep the console width stable when the tray reveals its browse and import actions.
    result.referenceTray = line.removeFromRight(referenceToggleWidth + referenceActionsWidth);
    line.removeFromRight(gap);
    result.status = line;
    return result;
}

}
