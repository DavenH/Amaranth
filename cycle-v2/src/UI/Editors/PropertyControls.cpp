#include "UI/Editors/PropertyControls.h"

#include "UI/Editors/PropertyControlLookAndFeel.h"

namespace CycleV2 {

using namespace juce;

String morphAxisLinkTooltip(const String& axis, bool linked) {
    return axis + " rail ends move " + (linked ? "together" : "independently")
            + ". Click to move them " + (linked ? "independently" : "together") + ". (L)";
}

void paintMorphRailLink(Graphics& g, Rectangle<float> bounds, Colour axis, bool linked, bool hover, bool focus) {
    const auto badge = bounds.withSizeKeepingCentre(24.f, 24.f);
    const auto c = bounds.getCentre();
    g.setColour(hover ? Colour(0xff35404e) : linked ? axis.withAlpha(0.1f) : Colour(0xff1a222c));
    g.fillRoundedRectangle(badge, 4.f);
    g.setColour(focus ? propertyControlFocusColour() : linked ? axis.withAlpha(0.8f) : Colour(0xff455363));
    g.drawRoundedRectangle(badge.reduced(0.5f), 4.f, 1.f);
    g.setColour(linked ? axis : Colour(0xff7b899a));
    g.drawLine(c.x - 5.f, c.y + 5.f, c.x + 5.f, c.y + 5.f, 1.5f);
    for (float x : { c.x - 5.f, c.x + 5.f }) {
        const auto dot = Rectangle<float>(4.5f, 4.5f).withCentre({ x, c.y + 5.f });
        if (!linked && x > c.x) {
            g.setColour(Colour(0xff1a222c));
            g.fillEllipse(dot);
            g.setColour(Colour(0xffbdc9d6));
            g.drawEllipse(dot, 1.3f);
            continue;
        }
        g.setColour(axis);
        g.fillEllipse(dot);
        g.drawArrow({ x, c.y + 1.f, x, c.y - 7.f }, 1.5f, 7.f, 4.f);
    }
}

}
