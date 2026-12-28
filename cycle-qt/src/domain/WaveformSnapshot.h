#pragma once

#include <vector>

namespace CycleQt {

struct WavePoint {
    float phase;
    float amplitude;
};

struct WaveformSnapshot {
    std::vector<WavePoint> points;
    int zeroIndex {};
    int oneIndex {};
    bool active { true };
    bool drawScales { true };
};

}
