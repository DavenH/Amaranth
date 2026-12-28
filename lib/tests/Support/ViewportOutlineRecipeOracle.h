#pragma once

#include <optional>
#include <vector>

#include "Obj/Color.h"
#include "UI/Panels/ZoomRect.h"

// Frozen from Panel::drawOutline at d2c3e646 before extracting its recipe.
// Does not call ViewportPresentation or ViewportGeometry. In particular, the
// border retains drawRect(..., true), even though its inputs are already pixels.
namespace ViewportOutlineRecipeOracle {

struct Rect {
    float x1 {};
    float y1 {};
    float x2 {};
    float y2 {};
    Color colour;
    bool scale {};
};

struct Recipe {
    Color maskColour { 0.1f };
    std::vector<Rect> masks;
    std::optional<Rect> border;
};

inline Recipe original(int width, int height, int left, int right, int vertical) {
    const float x1 = float(left);
    const float x2 = float(width - right);
    const float y1 = float(height - vertical);
    const float y2 = float(vertical);
    Recipe result;
    if (vertical != 0) {
        result.masks.push_back({ 0, 0, float(width), y2, Color(0.1f), false });
        result.masks.push_back({ 0, y1, float(width), float(height), Color(0.1f), false });
    }
    if (left != 0) {
        result.masks.push_back({ 0, y1, x1, y2, Color(0.1f), false });
    }
    if (right != 0) {
        result.masks.push_back({ x2, y1, float(width), y2, Color(0.1f), false });
    }
    if (left + right + vertical > 0) {
        result.border = Rect { x1, y1, x2, y2, Color(0.2f), true };
    }
    return result;
}

inline Rect projectedBorder(Rect border, int width, int height, int left, int right, int vertical,
                            const ZoomRect& zoom) {
    border.x1 = (border.x1 - zoom.x) / zoom.w * float(width - left - right) + float(left);
    border.x2 = (border.x2 - zoom.x) / zoom.w * float(width - left - right) + float(left);
    border.y1 = (1 - zoom.y - border.y1) / zoom.h * float(height - 2 * vertical) + float(vertical);
    border.y2 = (1 - zoom.y - border.y2) / zoom.h * float(height - 2 * vertical) + float(vertical);
    border.scale = false;
    return border;
}

}
