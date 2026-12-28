#include <Curve/Rasterization/RenderResult.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

#include "NumericWaveformSnapshot.h"

namespace CycleQt {
namespace {
    std::shared_ptr<const WaveformSnapshot> copyWaveform(
            const Buffer<float>& x, const Buffer<float>& y, int zeroIndex, int oneIndex,
            bool sampleable, bool active, bool drawScales) {
        if (!sampleable || x.empty() || x.size() != y.size()) {
            return {};
        }
        auto snapshot = std::make_shared<WaveformSnapshot>();
        snapshot->zeroIndex = zeroIndex;
        snapshot->oneIndex = oneIndex;
        snapshot->active = active;
        snapshot->drawScales = drawScales;
        snapshot->points.reserve(x.size());
        for (int index = 0; index < x.size(); ++index) {
            snapshot->points.push_back({ x[index], y[index] });
        }
        return snapshot;
    }
}

std::shared_ptr<const WaveformSnapshot> numericWaveformSnapshot(
        const Rasterization::RenderResult& result, bool active, bool drawScales) {
    const auto& wave = result.waveform;
    return copyWaveform(wave.waveX, wave.waveY, wave.zeroIndex, wave.oneIndex,
            result.sampleable, active, drawScales);
}

std::shared_ptr<const WaveformSnapshot> numericWaveformSnapshot(
        const Rasterization::SnapshotView& result, bool active, bool drawScales) {
    return copyWaveform(result.waveX(), result.waveY(), result.zeroIndex(), result.oneIndex(),
            result.isSampleable(), active, drawScales);
}

}
