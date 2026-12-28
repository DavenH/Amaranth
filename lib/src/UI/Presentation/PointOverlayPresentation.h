#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "../../Array/BufferXY.h"
#include "../../Obj/Color.h"

class DepthVert;
class Dimensions;
struct Intercept;
class SimpleIcpt;
class Vertex;
class VertexFrame;

namespace PointOverlayPresentation {

struct Points {
    std::vector<float> x;
    std::vector<float> y;

    int size() const { return static_cast<int>(x.size()); }
    bool empty() const { return x.empty(); }
    void resize(int size);
    BufferXY buffers();
};

struct Geometry {
    Points intercepts;
    Points viewable;
    Points line;
};

// Hover replaces only current; selected coordinates retain their publication.
struct Selection {
    std::shared_ptr<const Points> selected;
    std::optional<Vertex2> current;
};

struct Sizes {
    float white { 2.f };
    float selected { 3.f };
    float black { 5.f };
    float highlight { 7.f };
};

enum class FontKind { Caption, Medium, Large };

struct FontStyle {
    FontKind kind { FontKind::Caption };
    float height {};
    bool standardSize {};
};

struct Style {
    Color black { 0.f, 0.f, 0.f };
    Color white { 1.f, 1.f, 1.f };
    Color selected { 0.8f, 0.f, 0.55f };
    Color highlight { 1.f, 0.8f, 0.f };
    Color line { 0.2f, 0.2f, 0.2f, 0.9f };
    float lineWidth { 1.f };
};

enum class Group { Current, Intercepts, Viewable, Selected };

struct Pass {
    Group group;
    Color colour;
    float diameter;
};

Sizes sizes(int pointSizeScale, float interceptScale = 1.f);
FontStyle fontStyle(int pointSizeScale);
float densityScale(float renderScale);
bool visible(bool hoverOnly, bool mouseOver);
std::array<Pass, 6> passes(const Sizes& sizes);

void copyIntercepts(Points& points, const std::vector<Intercept>& intercepts, bool hiddenDimensions = false);
void copyIntercepts(Points& points, const std::vector<SimpleIcpt>& intercepts);
void copyViewable(Points& points, const std::vector<DepthVert>& vertices);
void copySelected(Points& points, const std::vector<Vertex*>& selected,
                  const std::vector<VertexFrame>& moving, const Dimensions& dimensions,
                  bool wraps, const std::function<bool(const Vertex&)>& shouldDraw = {});
void interceptLine(Points& points, const std::vector<Intercept>& intercepts, bool cyclic);
std::optional<Vertex2> currentPoint(const std::vector<Intercept>& intercepts,
                                   const std::vector<DepthVert>& viewable,
                                   int interceptIndex, int freeIndex, bool hiddenDimensions);
std::optional<Vertex2> currentPoint(const std::vector<SimpleIcpt>& intercepts,
                                   const std::vector<DepthVert>& viewable,
                                   int interceptIndex, int freeIndex);

}
