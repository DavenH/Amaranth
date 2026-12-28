#include "PointOverlayPresentation.h"

#include "../../Curve/Mesh/DepthVert.h"
#include "../../Curve/Mesh/Intercept.h"
#include "../../Curve/Mesh/SimpleIcpt.h"
#include "../../Curve/Mesh/Vertex.h"
#include "../../Inter/Dimensions.h"
#include "../../Inter/PanelState.h"
#include "../../Util/CommonEnums.h"

#include "JustifiedTextPresentation.h"

namespace PointOverlayPresentation {
namespace {

template<class InterceptType>
std::optional<Vertex2> pointAtCurrentIndex(const std::vector<InterceptType>& intercepts,
                                         const std::vector<DepthVert>& viewable,
                                         int interceptIndex, int freeIndex) {
    if (interceptIndex == -1) {
        if (!juce::isPositiveAndBelow(freeIndex, static_cast<int>(viewable.size()))) {
            return std::nullopt;
        }
        return Vertex2(viewable[freeIndex].x, viewable[freeIndex].y);
    }
    if (!juce::isPositiveAndBelow(interceptIndex, static_cast<int>(intercepts.size()))) {
        return std::nullopt;
    }
    return Vertex2(intercepts[interceptIndex].x, intercepts[interceptIndex].y);
}

}

void Points::resize(int size) {
    x.resize(static_cast<std::size_t>(size));
    y.resize(static_cast<std::size_t>(size));
}

BufferXY Points::buffers() {
    return { { x.data(), size() }, { y.data(), size() } };
}

Sizes sizes(int pointSizeScale, float interceptScale) {
    Sizes result;
    while (pointSizeScale >= ScaleSizes::ScaleMed) {
        result.white += 2.f;
        result.selected += 2.f;
        result.black += 3.f;
        result.highlight += 4.f;
        pointSizeScale /= 2;
    }
    result.white *= interceptScale;
    result.selected *= interceptScale;
    result.black *= interceptScale;
    result.highlight *= interceptScale;
    return result;
}

FontStyle fontStyle(int pointSizeScale) {
    switch (pointSizeScale) {
        case ScaleSizes::ScaleSmall: return { FontKind::Caption, JustifiedTextPresentation::captionHeight, true };
        case ScaleSizes::ScaleMed:   return { FontKind::Medium, 12.f, true };
        case ScaleSizes::ScaleLarge: return { FontKind::Large, 16.f, true };
        default:                    return { FontKind::Caption, JustifiedTextPresentation::captionHeight, false };
    }
}

float densityScale(float renderScale) {
    constexpr float referenceRetinaScale = 2.f;
    constexpr float minimumRasterScale = 0.65f;
    return juce::jlimit(minimumRasterScale, 1.f, renderScale / referenceRetinaScale);
}

bool visible(bool hoverOnly, bool mouseOver) {
    return !hoverOnly || mouseOver;
}

std::array<Pass, 6> passes(const Sizes& sizes) {
    const Style style;
    return {{
        { Group::Current, style.highlight, sizes.highlight },
        { Group::Intercepts, style.black, sizes.black },
        { Group::Intercepts, style.white, sizes.white },
        { Group::Viewable, style.black, sizes.black },
        { Group::Viewable, style.white, sizes.white },
        { Group::Selected, style.selected, sizes.selected }
    }};
}

void copyIntercepts(Points& points, const std::vector<Intercept>& intercepts, bool hiddenDimensions) {
    points.resize(static_cast<int>(intercepts.size()));
    int count {};
    for (const auto& intercept : intercepts) {
        if (hiddenDimensions && intercept.cube == nullptr) {
            continue;
        }
        points.x[static_cast<std::size_t>(count)] = intercept.x;
        points.y[static_cast<std::size_t>(count)] = intercept.y;
        ++count;
    }
    points.resize(count);
}

void copyIntercepts(Points& points, const std::vector<SimpleIcpt>& intercepts) {
    points.resize(static_cast<int>(intercepts.size()));
    for (int index = 0; index < points.size(); ++index) {
        points.x[index] = intercepts[index].x;
        points.y[index] = intercepts[index].y;
    }
}

void copyViewable(Points& points, const std::vector<DepthVert>& vertices) {
    points.resize(static_cast<int>(vertices.size()));
    for (int index = 0; index < points.size(); ++index) {
        points.x[index] = vertices[index].x;
        points.y[index] = vertices[index].y;
    }
}

void copySelected(Points& points, const std::vector<Vertex*>& selected,
                  const std::vector<VertexFrame>& moving, const Dimensions& dimensions,
                  bool wraps, const std::function<bool(const Vertex&)>& shouldDraw) {
    const int count = static_cast<int>(moving.empty() ? selected.size() : moving.size());
    const auto vertexAt = [&](int index) -> const Vertex& {
        return moving.empty() ? *selected[index] : *moving[index].vert;
    };
    int visibleCount = 0;
    for (int index = 0; index < count; ++index) {
        visibleCount += (!shouldDraw || shouldDraw(vertexAt(index))) ? 1 : 0;
    }
    points.resize(visibleCount);
    int visibleIndex = 0;
    for (int index = 0; index < count; ++index) {
        const auto& vertex = vertexAt(index);
        if (shouldDraw && !shouldDraw(vertex)) {
            continue;
        }
        float values[] { vertex.values[dimensions.x], vertex.values[dimensions.y] };
        const int axes[] { dimensions.x, dimensions.y };
        if (wraps) {
            for (int axis = 0; axis < 2; ++axis) {
                if (values[axis] > 1.f && axes[axis] == Vertex::Phase) {
                    values[axis] -= 1.f;
                }
            }
        }
        points.x[visibleIndex] = values[0];
        points.y[visibleIndex] = values[1];
        ++visibleIndex;
    }
}

void interceptLine(Points& points, const std::vector<Intercept>& intercepts, bool cyclic) {
    if (intercepts.empty()) {
        points.resize(0);
        return;
    }
    points.resize(static_cast<int>(intercepts.size()) + (cyclic ? 2 : 0));
    int start = 0;
    if (cyclic) {
        points.x[0] = intercepts.back().x - 1.f;
        points.y[0] = intercepts.back().y;
        ++start;
    }
    for (int index = 0; index < static_cast<int>(intercepts.size()); ++index) {
        points.x[index + start] = intercepts[index].x;
        points.y[index + start] = intercepts[index].y;
    }
    if (cyclic) {
        points.x.back() = intercepts.front().x + 1.f;
        points.y.back() = intercepts.front().y;
    }
}

std::optional<Vertex2> currentPoint(const std::vector<Intercept>& intercepts,
                                   const std::vector<DepthVert>& viewable,
                                   int interceptIndex, int freeIndex, bool hiddenDimensions) {
    if (hiddenDimensions && juce::isPositiveAndBelow(interceptIndex, static_cast<int>(intercepts.size()))
            && intercepts[interceptIndex].cube == nullptr && interceptIndex > 0) {
        --interceptIndex;
    }
    return pointAtCurrentIndex(intercepts, viewable, interceptIndex, freeIndex);
}

std::optional<Vertex2> currentPoint(const std::vector<SimpleIcpt>& intercepts,
                                   const std::vector<DepthVert>& viewable,
                                   int interceptIndex, int freeIndex) {
    return pointAtCurrentIndex(intercepts, viewable, interceptIndex, freeIndex);
}

}
