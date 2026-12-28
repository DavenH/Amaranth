#include <Curve/GuideCurveMesh.h>
#include <UI/Presentation/SelectorPresentation.h>

#include "GuideCurvePresentation.h"

namespace GuideCurvePresentation {

juce::String pointerCoordinates(float worldX, float worldY, double padding) {
    const float inverseSize = 1.f / float(1.f - 2.f * padding);
    const float normalizedX = (worldX - padding) * inverseSize;
    return juce::String(normalizedX, 2) + ", " + juce::String(worldY, 2);
}

CurveViewportPresentation viewport(float padding) {
    CurveViewportPresentation result;
    result.bipolar = true;
    result.colourA = EffectCurvePresentation::colour();
    result.colourB = EffectCurvePresentation::colour();
    result.title = "Guide Curves";
    result.nameCorner = { -25.f, 5.f };
    result.grid = { padding, padding, 0.f, 0.f, false };
    result.initialZoom = { 0.5f * padding, 0.f, 1.f - padding, 1.f };
    result.haveVerticalScrollbar = false;
    return result;
}

std::array<Slider, 3> sliders() {
    return {{
        { "noise", "Noise Level", Color(1.f, 0.75f, 0.26f).toColour() },
        { "offset", "Random DC Offset Range", juce::Colour(168, 19, 116) },
        { "phase", "Random Phase Range", juce::Colour(77, 143, 229) }
    }};
}

PanelControlsPresentation::Spec controlSlots() {
    PanelControlsPresentation::Spec result;
    result.leftItems = { { SelectorPresentation::expandedSize, 24 }, { 2, 24 } };
    result.rightItems = { { 36, 24 }, { 8, 24 } };
    result.sliderCount = 3;
    result.haveMeshSelector = true;
    return result;
}

Controls controls(int width, int height) {
    Controls result;
    result.frame = PanelControlsPresentation::frame(width, height, controlSlots());
    result.layerSelector = result.frame.leftItems.front();
    result.membership = PanelControlsPresentation::verticalButtonPair(result.frame.rightItems.front());
    return result;
}

}
