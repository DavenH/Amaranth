#pragma once

#include <vector>

#include "../../Array/Buffer.h"
#include "../Panels/ZoomRect.h"

namespace ViewportGeometry {

inline constexpr int maxMajorLines = 64;
inline constexpr int maxMinorLines = 256;
inline constexpr float defaultZoomRatio = 1.259921f;

struct Bounds {
    int width;
    int height;
    int paddingLeft {};
    int paddingRight {};
    int verticalPadding {};
};

struct GridSpec {
    float paddingLeft {};
    float paddingRight {};
    float paddingTop {};
    float paddingBottom {};
    bool timeRelevant {};
};

// Caller-owned views are resized in place, so rendering and snapping see the same grid.
// Vertical minor storage needs maxMinorLines + 1 entries for the original inclusive endpoint.
// Retain buffer-start alignment too: SIMD ramp rounding can depend on it.
struct GridBuffers {
    Buffer<float>& verticalMajor;
    Buffer<float>& verticalMinor;
    Buffer<float>& horizontalMajor;
    Buffer<float>& horizontalMinor;
};

// Optional caller-prepared world coordinates, independent of the regular grid spacing.
struct HorizontalGrid {
    std::vector<float> major;
    std::vector<float> minor;

    bool operator==(const HorizontalGrid& other) const;
};

void setHorizontalGrid(GridBuffers buffers, const HorizontalGrid& grid);

enum class Axis { Horizontal, Vertical };

struct ZoomAnchors {
    bool bottom { true };
    bool centre { true };
    bool left { true };
    bool right { true };
    bool top { true };
};

float scaleX(float x, const Bounds& bounds, const ZoomRect& zoom);
float scaleY(float y, const Bounds& bounds, const ZoomRect& zoom);
float scaleXNoZoom(float x, const Bounds& bounds);
float scaleYNoZoom(float y, const Bounds& bounds);
float invertX(int x, const Bounds& bounds, const ZoomRect& zoom);
float invertY(int y, const Bounds& bounds, const ZoomRect& zoom);

// These original no-zoom/delta inverses intentionally use full bounds, without padding.
float invertXNoZoom(int x, const Bounds& bounds);
float invertYNoZoom(int y, const Bounds& bounds);
float invertDeltaX(int x, const Bounds& bounds, const ZoomRect& zoom);
float invertDeltaY(int y, const Bounds& bounds, const ZoomRect& zoom);

// Preserve the original Buffer operation order rather than substituting scalar transforms.
void scaleX(Buffer<float> values, const Bounds& bounds, const ZoomRect& zoom);
void scaleY(Buffer<float> values, const Bounds& bounds, const ZoomRect& zoom);
void scaleXNoZoom(Buffer<float> values, const Bounds& bounds);
void scaleYNoZoom(Buffer<float> values, const Bounds& bounds);

void updateGrid(
        const Bounds& bounds,
        const ZoomRect& zoom,
        const GridSpec& spec,
        GridBuffers buffers,
        bool onlyVertical = false);

bool isValidZoom(const ZoomRect& zoom);
void constrainZoom(ZoomRect& zoom);
// Mutation and constraint/notification are separate phases, matching the original zoom listeners.
void zoomIn(
        ZoomRect& zoom,
        const Bounds& bounds,
        Axis axis,
        int mouseX,
        int mouseY,
        float ratio,
        const ZoomAnchors& anchors = {});
void zoomOut(ZoomRect& zoom, const Bounds& bounds, Axis axis, int mouseX, int mouseY, float ratio);

// Returns the requested start; the host retains scrollbar range clamping and notifications.
float horizontalPanStart(const ZoomRect& zoom, float wheelDelta);
// Empty data resets the vertical view but, like ZoomPanel, does not request a zoom notification.
bool contractToRange(ZoomRect& zoom, Buffer<float> y);
void zoomToAttack(ZoomRect& zoom);
void zoomToFull(ZoomRect& zoom, bool horizontal, bool vertical);

}
