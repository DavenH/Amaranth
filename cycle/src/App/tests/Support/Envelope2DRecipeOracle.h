#pragma once

#include <array>
#include <vector>

#include <Algo/Resampling.h>
#include <Array/BufferXY.h>
#include <Obj/Color.h>
#include <Obj/ColorPos.h>

// Frozen before extraction from Envelope2D.cpp at d2c3e646, lines 185-305.
// Independent of the extracted presenters. The cp bound is checked before indexing:
// the original condition read past its two-element array after the sustain point.
namespace Envelope2DRecipeOracle {

struct Frame {
    std::vector<ColorPos> positions;
    float baseY {};
    float baseAlpha {};
};

inline Frame frame(const BufferXY& xy, Buffer<float> alpha, float loopStart, float sustain,
                   float stop, float baseY, bool bipolar, bool active, bool hasLoop = true) {
    const Color blue(0.5f, 0.71f, 1.f, active ? 0.75f : 0.45f);
    const Color brown(0.6f, 0.45f, 0.25f, active ? 1.f : 0.45f);
    const Color red(0.5f, 0.2f, 0.25f, active ? 1.f : 0.45f);
    std::array<Color, 3> colours { blue, hasLoop ? brown : blue, red };
    const std::array<float, 2> changes { loopStart, sustain };
    Frame result;
    result.baseY = baseY;
    result.baseAlpha = blue.alpha() * 0.2f;
    if (xy.size() == 0) {
        return result;
    }

    int i = 0;
    while (i < xy.size() - 1 && xy.x[i + 1] < 0) {
        ++i;
    }
    size_t cp = 0;
    while (cp < changes.size() && xy.x[i] > changes[cp]) {
        ++cp;
    }
    Color section = colours[cp];
    result.positions.push_back({ xy.x[i] - 5, xy.y[i], section.withAlpha(alpha.front()) });
    for (; i < xy.size(); ++i) {
        const bool last = i == xy.size() - 1;
        const bool crossing = bipolar && !last && (xy.y[i] - baseY) * (xy.y[i + 1] - baseY) < 0;
        result.positions.push_back({ xy.x[i], xy.y[i], section.withAlpha(alpha[i]) });
        for (size_t j = 0; !last && j < changes.size(); ++j) {
            const float x = changes[j];
            if (x >= xy.x[i] && x <= xy.x[i + 1]) {
                const float y = Resampling::lerp(xy.x[i], xy.y[i], xy.x[i + 1], xy.y[i + 1], x);
                if (j < 1) {
                    result.positions.push_back({ x, y, colours[j].withAlpha(alpha[i]) });
                }
                result.positions.push_back({ x + 0.0001f, y, colours[j + 1].withAlpha(alpha[i]) });
                section = colours[j + 1];
            }
        }
        if (!last && stop >= xy.x[i] && stop <= xy.x[i + 1]) {
            const float y = Resampling::lerp(xy.x[i], xy.y[i], xy.x[i + 1], xy.y[i + 1], stop);
            result.positions.push_back({ stop, y, section.withAlpha(alpha[i]) });
            break;
        }
        if (crossing) {
            const float m = (xy.y[i + 1] - xy.y[i]) / (xy.x[i + 1] - xy.x[i]);
            const float x = (m * xy.x[i] - xy.y[i] + baseY) / m;
            result.positions.push_back({ x, baseY, section.withAlpha(alpha[i]) });
        }
    }
    return result;
}

}
