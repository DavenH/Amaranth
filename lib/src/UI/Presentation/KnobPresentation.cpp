#include <algorithm>
#include <cmath>

#include "KnobPresentation.h"

namespace KnobPresentation {
namespace {

Geometry geometryFor(const Input& input) {
    const float pi = juce::MathConstants<float>::pi;
    Geometry geometry;
    geometry.centre = { input.width / 2.f, input.height / 2.f };
    geometry.size = float(std::min(input.width, input.height));
    geometry.outerRadius = geometry.size * (input.radii.inner + input.radii.band) / 2.f;
    geometry.innerRadius = geometry.size * input.radii.inner / 2.f;
    geometry.startAngle = pi + input.gapAngle / 2;
    geometry.valueAngle = pi + input.gapAngle / 2 + input.value * (2 * pi - input.gapAngle);
    geometry.endAngle = 3 * pi - input.gapAngle / 2;
    geometry.lightStartAngle = (1 - input.value) * (2 * pi - input.gapAngle) + input.gapAngle / 2;
    geometry.dividerAngle = input.gapAngle / 2;
    return geometry;
}

juce::Point<float> lowerPoint(const Geometry& geometry, float radius, float angle) {
    return { geometry.centre.x + radius * std::sin(angle), geometry.centre.y + radius * std::cos(angle) };
}

juce::Path lightPath(const Geometry& geometry) {
    const auto inner = lowerPoint(geometry, geometry.innerRadius, geometry.lightStartAngle);
    const auto outer = lowerPoint(geometry, geometry.outerRadius, geometry.lightStartAngle);
    const auto end = lowerPoint(geometry, geometry.innerRadius, geometry.dividerAngle);
    const auto centre = geometry.centre;
    juce::Path light;
    light.startNewSubPath(inner);
    light.lineTo(outer);
    light.addCentredArc(centre.x, centre.y, geometry.outerRadius, geometry.outerRadius, 0,
                        geometry.valueAngle, geometry.endAngle);
    light.lineTo(end);
    light.addCentredArc(centre.x, centre.y, geometry.innerRadius, geometry.innerRadius, 0,
                        geometry.endAngle, geometry.valueAngle);
    light.closeSubPath();
    return light;
}

juce::Path bandPath(const Geometry& geometry) {
    const auto centre = geometry.centre;
    const juce::Point<float> start(centre.x + geometry.outerRadius * std::sin(geometry.startAngle),
                                   centre.y - geometry.outerRadius * std::cos(geometry.startAngle));
    const auto end = lowerPoint(geometry, geometry.innerRadius, geometry.dividerAngle);
    juce::Path band;
    band.startNewSubPath(start);
    band.addCentredArc(centre.x, centre.y, geometry.outerRadius, geometry.outerRadius, 0,
                       geometry.startAngle, geometry.endAngle);
    band.lineTo(end);
    band.addCentredArc(centre.x, centre.y, geometry.innerRadius, geometry.innerRadius, 0,
                       geometry.endAngle, geometry.startAngle);
    band.lineTo(start);
    band.closeSubPath();
    return band;
}

Divider dividerFor(const Geometry& geometry) {
    Divider divider;
    divider.line = { lowerPoint(geometry, geometry.innerRadius, geometry.dividerAngle),
                     lowerPoint(geometry, geometry.outerRadius, geometry.dividerAngle) };
    // This is the original Graphics::drawLine primitive, not a backend-dependent pen stroke.
    divider.shape.addLineSegment(divider.line, divider.thickness);
    return divider;
}

}

juce::Colour defaultColour() {
    return juce::Colour::greyLevel(0.65f);
}

RadiusFactors resizedFactors(int width, int height) {
    const float size = float(std::min(width, height));
    return { 0.57f, std::max(4.f / size, 0.22f) };
}

bool hasDefinedGeometry(const Input& input) {
    if (input.width <= 0 || input.height <= 0 || !std::isfinite(input.value)
            || !std::isfinite(input.gapAngle) || !std::isfinite(input.radii.inner) || !std::isfinite(input.radii.band)) {
        return false;
    }
    const auto geometry = geometryFor(input);
    return std::isfinite(geometry.outerRadius) && std::isfinite(geometry.innerRadius)
            && std::isfinite(geometry.valueAngle) && std::isfinite(geometry.lightStartAngle);
}

Result calculate(const Input& input) {
    const auto geometry = geometryFor(input);
    const auto centre = geometry.centre;
    return {
        geometry,
        bandPath(geometry),
        lightPath(geometry),
        { juce::Colour::greyLevel(0.17f), { centre.x, centre.y + 5 }, input.colour, { -5, -5 } },
        { juce::Colour::greyLevel(0.8f), centre, juce::Colour::greyLevel(0.3f), { 0, 0 } },
        { geometry.size < 28 ? 2.f : 3.f, juce::Colours::black.withAlpha(0.3f) },
        dividerFor(geometry)
    };
}

Text textForBounds(int width, int height, int textAdvance) {
    return { { (width - textAdvance) / 2, height / 2 + 3 }, juce::Colour::greyLevel(0.6f) };
}

}
