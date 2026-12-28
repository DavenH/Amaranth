#include <algorithm>

#include "CubeDisplayPresentation.h"

namespace CubeDisplayPresentation {
namespace {

using Points = std::array<juce::Point<float>, cornerCount>;

constexpr float scale = 0.75f;
constexpr float matrix[4][2] = {
    { float(scale * 0.7), float(scale * 0.4) },
    { float(scale * 0.0), float(scale * 0.9) },
    { float(scale * 0.9), float(scale * -0.3) },
    { float(scale * 0.25), float(scale * 0.4) }
};
constexpr int faces[faceCount][4] = {
    { 0, 2, 3, 1 },
    { 4, 5, 7, 6 },
    { 0, 4, 5, 1 },
    { 2, 6, 7, 3 },
    { 0, 2, 6, 4 },
    { 3, 7, 6, 2 }
};
constexpr float unitCorners[cornerCount][3] = {
    { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 },
    { 0, 0, 1 }, { 1, 0, 1 }, { 0, 1, 1 }, { 1, 1, 1 }
};

juce::Point<float> project(float key, float mod, float time) {
    juce::Point<float> point;
    point.x += matrix[0][0] * key;
    point.x += matrix[1][0] * mod;
    point.x += matrix[2][0] * time;
    point.x += matrix[3][0];
    point.y += matrix[0][1] * key;
    point.y += matrix[1][1] * mod;
    point.y += matrix[2][1] * time;
    point.y += matrix[3][1];
    return point;
}

Points projectedUnit(float size, float expansion) {
    const float halfZ = expansion * 0.5f;
    const float oneZ = 1 + expansion;
    Points points;
    for (int i = 0; i < cornerCount; ++i) {
        points[i] = project(oneZ * unitCorners[i][0] - halfZ,
                            oneZ * unitCorners[i][1] - halfZ,
                            oneZ * unitCorners[i][2] - halfZ) * size;
    }
    return points;
}

std::array<juce::Colour, 3> axisColours() {
    return {{ juce::Colour(0.65f, 0.65f, 0.64f, 1.f),
              juce::Colour(0.95f, 0.65f, 0.4f, 1.f),
              juce::Colour(0.11f, 0.65f, 0.45f, 1.f) }};
}

Face faceFor(const Points& points, int index, int centreCorner, int edgeCorner,
             juce::Colour inner, juce::Colour outer) {
    const auto* face = faces[index];
    const auto edge = points[face[edgeCorner]];
    // Both legacy radial fills use the endpoint's x for its y coordinate too.
    return { {{ points[face[0]], points[face[1]], points[face[2]], points[face[3]] }},
             points[face[centreCorner]], { edge.x, edge.x }, inner, outer };
}

juce::Point<float> cursorFor(const Points& unit, float time, float red, float blue) {
    return ((unit[2] * (1 - blue) + unit[0] * blue) * (1 - red) +
            (unit[3] * (1 - blue) + unit[1] * blue) * red) * (1 - time) +
           ((unit[6] * (1 - blue) + unit[4] * blue) * (1 - red) +
            (unit[7] * (1 - blue) + unit[5] * blue) * red) * time;
}

}

Background background(int width, int height) {
    const float size = std::min(width, height) * 0.65;
    const auto unit = projectedUnit(size, 0.f);
    const auto ink = juce::Colour::greyLevel(0.25f);
    Background result;
    for (int i = 0; i < faceCount; ++i) {
        result[i] = faceFor(unit, i, 0, 2, ink, ink.withAlpha(0.f));
    }
    return result;
}

Foreground foreground(const Input& input) {
    const float size = std::min(input.width, input.height) * 0.65;
    const auto unit = projectedUnit(size, 0.f);
    const auto expanded = projectedUnit(size, 0.1f);
    const auto colours = axisColours();
    Foreground result;
    result.axes = {{ { expanded[0], expanded[2], colours[0], 3.f },
                     { expanded[2], expanded[3], colours[1], 3.f },
                     { expanded[3], expanded[7], colours[2], 3.f } }};
    const auto cursor = cursorFor(unit, input.envelope ? 0.f : input.time, input.red, input.blue);
    result.cursor = { cursor.x - 1.f, cursor.y - 1.f, 2.f, 2.f };
    result.cursorInk = juce::Colours::white;
    if (!input.corners) {
        return result;
    }

    Points cube;
    for (int i = 0; i < cornerCount; ++i) {
        const auto& corner = (*input.corners)[i];
        cube[i] = project(corner.red, 1 - corner.blue, input.envelope ? 0.f : corner.time);
    }
    if (cube[0].x == -1.f && cube[0].y == -1.f) {
        return result;
    }
    for (auto& point : cube) {
        point *= size;
    }
    result.hasSelection = true;
    for (int i = 0; i < faceCount; ++i) {
        const int colourIndex = (i == 0 || i == 1) ? 1 : (i == 2 || i == 3) ? 0 : 2;
        result.faces[i] = faceFor(cube, i, 1, 3, colours[colourIndex].withAlpha(0.7f),
                                 colours[colourIndex].withAlpha(0.3f));
    }

    const auto selected = linkedCorners(input.selectedCorner, input.linkTime, input.linkRed, input.linkBlue);
    result.markerCount = input.envelope ? 4 : cornerCount;
    for (int i = 0; i < result.markerCount; ++i) {
        result.markers[i] = { { cube[i].x - 2.f, cube[i].y - 2.f, 4.f, 4.f },
                              { cube[i].x - 0.75f, cube[i].y - 0.75f, 1.5f, 1.5f },
                              juce::Colours::black, selected[i] ? juce::Colours::red : juce::Colours::white };
    }
    return result;
}

std::array<bool, cornerCount> linkedCorners(int selectedCorner, bool linkTime, bool linkRed, bool linkBlue) {
    std::array<bool, cornerCount> selected {};
    if (selectedCorner < 0 || selectedCorner >= cornerCount) {
        return selected;
    }
    const int idx = selectedCorner;
    const int numLinks = int(linkTime) + int(linkRed) + int(linkBlue);
    selected[idx] = true;
    if (numLinks == 3) {
        selected.fill(true);
    } else if (numLinks == 2) {
        if (!linkBlue) {
            const int addand = (idx == 0 || idx == 2 || idx == 4 || idx == 6) ? 0 : 1;
            selected[0 + addand] = true;
            selected[2 + addand] = true;
            selected[4 + addand] = true;
            selected[6 + addand] = true;
        } else if (!linkRed) {
            const int addand = (idx == 0 || idx == 1 || idx == 4 || idx == 5) ? 0 : 2;
            selected[0 + addand] = true;
            selected[4 + addand] = true;
            selected[5 + addand] = true;
            selected[1 + addand] = true;
        } else if (!linkTime) {
            const int addand = (idx == 0 || idx == 1 || idx == 2 || idx == 3) ? 0 : 4;
            selected[0 + addand] = true;
            selected[1 + addand] = true;
            selected[2 + addand] = true;
            selected[3 + addand] = true;
        }
    } else if (numLinks == 1) {
        int addand = 0;
        if (linkTime) {
            addand = (idx == 0 || idx == 1 || idx == 2 || idx == 3) ? 4 : -4;
        } else if (linkRed) {
            addand = (idx == 0 || idx == 1 || idx == 4 || idx == 5) ? 2 : -2;
        } else if (linkBlue) {
            addand = (idx == 0 || idx == 2 || idx == 4 || idx == 6) ? 1 : -1;
        }
        selected[idx + addand] = true;
    }
    return selected;
}

}
