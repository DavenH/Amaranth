#pragma once

#include <optional>
#include <vector>

#include "JuceHeader.h"
#include "../../Array/Buffer.h"
#include "../../Array/BufferXY.h"
#include "../../Obj/Color.h"
#include "../../Obj/ColorPos.h"
#include "ViewportGeometry.h"

namespace CurvePresentation {

juce::String pointerCoordinates(float worldX, float worldY);
juce::String authoringKeys(bool is3D);
float outlineWidth(bool withinReshape);

struct Section {
    int start {};
    int size {};
};

// Positions carry curve-fill alpha; the renderer uses baseAlpha at baseY
// and always replaces position alpha with 1 for the outline.
struct Product {
    std::vector<ColorPos> positions;
    float baseY {};
    float baseAlpha {};
};

struct ColourStop {
    float x {};
    Color colour;
    bool keepBefore { true };

    bool operator==(const ColourStop& other) const;
};

// One continuous strip. Stops may preserve a sharp left edge or interpolate directly
// from the preceding sample; clipEnd terminates at the original segment intercept.
// Coordinates are world-space at publication and pixel-space at rendering.
struct ColouredSegments {
    Color initialColour;
    std::vector<ColourStop> stops;
    std::optional<float> clipEnd;

    bool operator==(const ColouredSegments& other) const;
};

ColouredSegments scaleSegments(
        ColouredSegments segments,
        const ViewportGeometry::Bounds& bounds,
        const ZoomRect& zoom,
        float activity = 1.f);
Product segmentedCurve(
        const BufferXY& scaled,
        Buffer<float> alpha,
        float baseY,
        bool bipolar,
        const ColouredSegments& segments);

// Preserve the exclusive end and four-sample guard; fewer than two samples select nothing.
Section sourceSection(const Buffer<float>& waveX, juce::Range<float> limits, int zeroIndex, int oneIndex);
void prepareAlpha(const Buffer<float>& y, Buffer<float> alpha, float baseAlpha);
Product colouredCurve(
        const BufferXY& scaled,
        Buffer<float> alpha,
        int viewportWidth,
        float baseY,
        bool bipolar,
        const Color& above,
        const Color& below);

}
