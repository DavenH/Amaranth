#include "CurvePresentation.h"

#include "../../Algo/Resampling.h"
#include "../../Array/VecOps.h"
#include "../../Util/Arithmetic.h"
#include "../../Util/NumberUtils.h"

namespace CurvePresentation {

juce::String authoringKeys(bool is3D) {
    return is3D ? "a, c, e, del" : "a, del";
}

juce::String pointerCoordinates(float worldX, float worldY) {
    return juce::String::formatted("%3.2f, %3.2f", worldX, worldY);
}

float outlineWidth(bool withinReshape) {
    return withinReshape ? 2.f : 1.f;
}

namespace {

void appendTransitions(Product& product, const BufferXY& xy, float alpha, int i,
                       const ColouredSegments& segments, Color& sectionColour) {
    for (size_t j = 0; j < segments.stops.size(); ++j) {
        const auto& stop = segments.stops[j];
        if (!NumberUtils::within(stop.x, xy.x[i], xy.x[i + 1])) {
            continue;
        }
        const float y = Resampling::lerp(xy.x[i], xy.y[i], xy.x[i + 1], xy.y[i + 1], stop.x);
        const Color before = j == 0 ? segments.initialColour : segments.stops[j - 1].colour;
        if (stop.keepBefore) {
            product.positions.push_back({ stop.x, y, before.withAlpha(alpha) });
        }
        product.positions.push_back({ stop.x + 0.0001f, y, stop.colour.withAlpha(alpha) });
        sectionColour = stop.colour;
    }
}

}

bool ColourStop::operator==(const ColourStop& other) const {
    return x == other.x && colour == other.colour && keepBefore == other.keepBefore;
}

bool ColouredSegments::operator==(const ColouredSegments& other) const {
    return initialColour == other.initialColour && stops == other.stops && clipEnd == other.clipEnd;
}

ColouredSegments scaleSegments(ColouredSegments segments, const ViewportGeometry::Bounds& bounds,
                              const ZoomRect& zoom, float activity) {
    segments.initialColour = segments.initialColour.withAlpha(segments.initialColour.alpha() * activity);
    for (auto& stop : segments.stops) {
        stop.x = ViewportGeometry::scaleX(stop.x, bounds, zoom);
        stop.colour = stop.colour.withAlpha(stop.colour.alpha() * activity);
    }
    if (segments.clipEnd) {
        segments.clipEnd = ViewportGeometry::scaleX(*segments.clipEnd, bounds, zoom);
    }
    return segments;
}

Product segmentedCurve(const BufferXY& scaled, Buffer<float> alpha, float baseY, bool bipolar,
                       const ColouredSegments& segments) {
    Product product;
    product.baseY = baseY;
    product.baseAlpha = segments.initialColour.alpha() * 0.2f;
    const int size = scaled.size();
    if (size == 0) {
        return product;
    }
    jassert(alpha.size() >= size);
    product.positions.reserve(size + 10);

    int i = 0;
    while (i < size - 1 && scaled.x[i + 1] < 0) {
        ++i;
    }
    size_t cp = 0;
    while (cp < segments.stops.size() && scaled.x[i] > segments.stops[cp].x) {
        ++cp;
    }
    Color sectionColour = cp == 0 ? segments.initialColour : segments.stops[cp - 1].colour;
    product.positions.push_back({ scaled.x[i] - 5, scaled.y[i], sectionColour.withAlpha(alpha.front()) });

    for (; i < size; ++i) {
        const bool isLast = i == size - 1;
        const bool crossing = bipolar && !isLast && (scaled.y[i] - baseY) * (scaled.y[i + 1] - baseY) < 0;
        product.positions.push_back({ scaled.x[i], scaled.y[i], sectionColour.withAlpha(alpha[i]) });
        if (!isLast) {
            appendTransitions(product, scaled, alpha[i], i, segments, sectionColour);
        }
        if (!isLast && segments.clipEnd && NumberUtils::within(*segments.clipEnd, scaled.x[i], scaled.x[i + 1])) {
            const float y = Resampling::lerp(scaled.x[i], scaled.y[i], scaled.x[i + 1], scaled.y[i + 1], *segments.clipEnd);
            product.positions.push_back({ *segments.clipEnd, y, sectionColour.withAlpha(alpha[i]) });
            break;
        }
        if (crossing) {
            const float slope = (scaled.y[i + 1] - scaled.y[i]) / (scaled.x[i + 1] - scaled.x[i]);
            const float x = (slope * scaled.x[i] - scaled.y[i] + baseY) / slope;
            product.positions.push_back({ x, baseY, sectionColour.withAlpha(alpha[i]) });
        }
    }
    return product;
}

Section sourceSection(const Buffer<float>& waveX, juce::Range<float> limits, int zeroIndex, int oneIndex) {
    if (waveX.size() < 2) {
        return {};
    }

    const bool extendsX = limits.getLength() > 1.f;
    int start = extendsX ? Arithmetic::binarySearch(limits.getStart(), waveX) : zeroIndex;
    const int end = extendsX ? Arithmetic::binarySearch(limits.getEnd(), waveX)
                             : juce::jmin(waveX.size() - 1, oneIndex + 4);

    if (start > 4) {
        start -= 4;
    }

    NumberUtils::constrain(start, 0, end);
    return { start, end - start };
}

void prepareAlpha(const Buffer<float>& y, Buffer<float> alpha, float baseAlpha) {
    if (y.empty()) {
        return;
    }

    VecOps::mul(y, 0.25f, alpha);
    alpha.abs().subCRev(0.5f).mul(baseAlpha);
}

Product colouredCurve(
        const BufferXY& scaled,
        Buffer<float> alpha,
        int viewportWidth,
        float baseY,
        bool bipolar,
        const Color& above,
        const Color& below) {
    Product product;
    product.baseY = baseY;
    product.baseAlpha = above.alpha() * 0.2f;

    const int size = scaled.size();
    if (size == 0) {
        return product;
    }

    jassert(alpha.size() >= size);
    product.positions.reserve(size + 10);

    int i = 0;
    while (i < size - 1 && scaled.x[i + 1] < 0) {
        ++i;
    }

    Color sectionColour = scaled.y[i] < baseY ? above : below;
    ColorPos current;
    // The legacy lead-in uses the first alpha even when left-screen samples were skipped.
    current.update(scaled.x[i] - 5, scaled.y[i], sectionColour.withAlpha(alpha.front()));
    product.positions.push_back(current);

    const auto right = float(viewportWidth);
    for (; i < size; ++i) {
        if (i > 0 && scaled.x[i - 1] > right) {
            continue;
        }

        const bool crossesBaseline = bipolar && i < size - 1
                && (scaled.y[i] - baseY) * (scaled.y[i + 1] - baseY) < 0;

        current.update(scaled.x[i], scaled.y[i], sectionColour.withAlpha(alpha[i]));
        product.positions.push_back(current);

        if (crossesBaseline) {
            const float slope = (scaled.y[i + 1] - scaled.y[i]) / (scaled.x[i + 1] - scaled.x[i]);
            const float crossingX = (slope * scaled.x[i] - scaled.y[i] + baseY) / slope;

            current.update(crossingX, baseY, sectionColour.withAlpha(alpha[i]));
            product.positions.push_back(current);

            sectionColour = scaled.y[i + 1] < baseY ? above : below;
            current.update(crossingX + 0.001f, baseY, sectionColour.withAlpha(alpha[i]));
            product.positions.push_back(current);
        }
    }

    return product;
}

}
