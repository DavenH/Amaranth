#pragma once

#include <memory>

#include "WaveformSnapshot.h"

namespace Rasterization {
    struct RenderResult;
    class SnapshotView;
}

namespace CycleQt {

std::shared_ptr<const WaveformSnapshot> numericWaveformSnapshot(
        const Rasterization::RenderResult& result, bool active, bool drawScales);
std::shared_ptr<const WaveformSnapshot> numericWaveformSnapshot(
        const Rasterization::SnapshotView& result, bool active, bool drawScales);

}
