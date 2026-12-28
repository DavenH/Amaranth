#include "CurveGuideTagPresentation.h"

#include "../../Curve/Curve.h"
#include "../../Util/Geometry.h"

namespace CurveGuideTagPresentation {
namespace {

void copyChannels(Anchor& anchor, const VertCube& cube, Counts* work) {
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        // NOLINTNEXTLINE(cert-str34-c): Guide channels use the signed -1 sentinel.
        anchor.channels[static_cast<std::size_t>(dimension)] = static_cast<int>(cube.guideCurveAt(dimension));
        if (work != nullptr) {
            ++work->channelCopies;
        }
    }
}

void appendTags(Frame& frame, const Anchor& anchor, const Vertex2& position, int frameBoundsHeight,
                const TagMetrics& metrics, const std::array<Color, Vertex::numElements>& colours, Counts* work) {
    int cumulativeWidth {};
    int count {};
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        if (work != nullptr) {
            ++work->tagVisits;
        }
        const int channel = anchor.channels[static_cast<std::size_t>(dimension)];
        if (!juce::isPositiveAndBelow(channel, static_cast<int>(metrics.size()))) {
            continue;
        }
        const auto& source = metrics[static_cast<std::size_t>(channel)];
        const float x = position.x + static_cast<float>(cumulativeWidth) - 2.f;
        const float y = juce::jmin(static_cast<float>(frameBoundsHeight) - source.getHeight(),
                position.y - source.getHeight() / 2.f + (count & 1 ? 1.f : 0.f));
        frame.tags.push_back({ dimension, channel, source,
                { float(juce::roundToInt(x)), float(juce::roundToInt(y)), source.getWidth(), source.getHeight() },
                colours[static_cast<std::size_t>(dimension)] });
        cumulativeWidth = static_cast<int>(static_cast<float>(cumulativeWidth) + source.getWidth());
        ++count;
        if (work != nullptr) {
            ++work->producedTags;
        }
    }
}

}

Prepared prepare(const std::vector<Curve>& curves, const std::function<bool(VertCube*)>& cubeAdmitted, Counts* work) {
    if (work != nullptr) {
        ++work->preparations;
    }
    Prepared prepared;
    prepared.anchors.reserve(curves.size());
    for (const auto& curve : curves) {
        if (work != nullptr) {
            ++work->curveVisits;
        }
        auto* cube = curve.b.cube;
        if (cube == nullptr || (cubeAdmitted && !cubeAdmitted(cube)) || !cube->isDeformed()) {
            continue;
        }
        Anchor anchor { Vertex2(curve.b.x, curve.b.y), curve.tp.d, {} };
        copyChannels(anchor, *cube, work);
        prepared.anchors.push_back(anchor);
    }
    return prepared;
}

Frame project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom,
              const TagMetrics& metrics, Counts* work) {
    if (work != nullptr) {
        ++work->projections;
    }
    Frame frame;
    if (metrics.empty()) {
        return frame;
    }
    const auto colours = SurfaceOverlayPresentation::tagColours();
    // Geometry's mature distance argument is int, including this truncation.
    const int spacing = static_cast<int>(1.5f * metrics.front().getHeight());
    for (const auto& anchor : prepared.anchors) {
        if (work != nullptr) {
            ++work->anchorVisits;
        }
        Vertex2 b(ViewportGeometry::scaleX(anchor.point.x, bounds, zoom),
                  ViewportGeometry::scaleY(anchor.point.y, bounds, zoom));
        Vertex2 d(ViewportGeometry::scaleX(anchor.transformPoint.x, bounds, zoom),
                  ViewportGeometry::scaleY(anchor.transformPoint.y, bounds, zoom));
        appendTags(frame, anchor, Geometry::getSpacedVertex(spacing, d, b), bounds.height, metrics, colours, work);
    }
    return frame;
}

}
