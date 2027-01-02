#pragma once

#include <UI/Properties/PropertyControls.h>

namespace CycleV2 {

using namespace Amaranth::Properties;

juce::String morphAxisLinkTooltip(const juce::String& axis, bool linked);
void paintMorphRailLink(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        juce::Colour accent,
        bool linked,
        bool hovered = false,
        bool focused = false);

}
