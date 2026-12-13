#include <Array/VecOps.h>

#include "GuideCurveTableDsp.h"

namespace {

constexpr int tableModulo = GuideCurveProvider::tableSize - 1;

int phaseOffsetFor(
        const GuideCurveTableParameters& parameters,
        const GuideCurveProvider::NoiseContext& context) {
    const int centredOffset = (context.phaseOffset & tableModulo)
            - GuideCurveProvider::tableSize / 2;
    return centredOffset * parameters.phaseOffsetLevel;
}

void copyScaled(const float* source, Buffer<float> destination, float gain) {
    if (gain == 1.f) {
        VecOps::copy(source, destination.get(), destination.size());
    } else {
        juce::FloatVectorOperations::copyWithMultiply(
                destination.get(), source, gain, destination.size());
    }
}

void addNoise(
        Buffer<float> destination,
        Buffer<float> noise,
        const GuideCurveTableParameters& parameters,
        const GuideCurveProvider::NoiseContext& context) {
    if (parameters.noiseLevel <= 0.f) {
        return;
    }

    const int noiseOffset = (parameters.seed + context.noiseSeed) & tableModulo;
    const int firstLength = jmin(destination.size(), noise.size() - noiseOffset);
    destination.withSize(firstLength).addProduct(
            noise.section(noiseOffset, firstLength),
            parameters.noiseLevel);

    if (destination.size() > firstLength) {
        destination.offset(firstLength).addProduct(
                noise.withSize(destination.size() - firstLength),
                parameters.noiseLevel);
    }
}

void addVerticalOffset(
        Buffer<float> destination,
        Buffer<float> noise,
        const GuideCurveTableParameters& parameters,
        const GuideCurveProvider::NoiseContext& context) {
    if (parameters.verticalOffsetLevel <= 0.f) {
        return;
    }

    const int offset = (parameters.seed + context.vertOffset) & tableModulo;
    destination.add(parameters.verticalOffsetLevel * noise[offset]);
}

}

void PreparedGuideCurveTable::prepare(Buffer<float> table) {
    tableSize = table.size();
    offsets.fill(-1);
    int sampleCount = 0;
    for (int ratio = 1; ratio <= maximumResolutionRatio; ++ratio) {
        const int size = tableSize / ratio;
        if (size > 0 && tableSize / size == ratio) {
            offsets[(size_t) ratio] = sampleCount;
            sampleCount += size;
        }
    }
    samples.resize((size_t) sampleCount);
    for (int ratio = 1; ratio <= maximumResolutionRatio; ++ratio) {
        const int offset = offsets[(size_t) ratio];
        if (offset >= 0) {
            Buffer<float>(samples.data() + offset, tableSize / ratio).downsampleFrom(table);
        }
    }
}

bool PreparedGuideCurveTable::copyTo(Buffer<float> destination, int phase, float gain) const {
    if (destination.empty() || phase < 0 || phase >= destination.size()) {
        return false;
    }
    const int ratio = tableSize / destination.size();
    if (ratio < 1 || ratio > maximumResolutionRatio
            || tableSize / ratio != destination.size()
            || offsets[(size_t) ratio] < 0) {
        return false;
    }
    const float* source = samples.data() + offsets[(size_t) ratio];
    const int count = destination.size() - phase;
    copyScaled(source + phase, destination.withSize(count), gain);
    if (phase > 0) {
        copyScaled(source, destination.offset(count), gain);
    }
    return true;
}

void GuideCurveTableDsp::initializeNoise(Buffer<float> noise) {
    uint32_t seed = 0x47554944u;
    noise.rand(seed).sub(0.5f);
}

int GuideCurveTableDsp::stableSeed(int guideIndex) {
    const uint32_t mixed = ((uint32_t) guideIndex + 1u) * 0x9e3779b9u;
    return (int) (mixed % (uint32_t) GuideCurveProvider::tableSize);
}

float GuideCurveTableDsp::tableValue(
        Buffer<Float32> table,
        Buffer<float> noise,
        const GuideCurveTableParameters& parameters,
        float progress,
        const GuideCurveProvider::NoiseContext& context) {
    const int tableIndex = (int) (progress * (float) tableModulo);
    const int sampleIndex = (tableIndex + phaseOffsetFor(parameters, context)) & tableModulo;
    const int noiseIndex = (context.noiseSeed + parameters.seed) & tableModulo;

    return table[sampleIndex]
            + parameters.noiseLevel * noise[noiseIndex]
            + parameters.verticalOffsetLevel * noise[context.vertOffset];
}

void GuideCurveTableDsp::sampleDownAddNoise(
        Buffer<Float32> table,
        Buffer<float> noise,
        Buffer<float> phaseScratch,
        const GuideCurveTableParameters& parameters,
        Buffer<float> destination,
        const GuideCurveProvider::NoiseContext& context,
        const PreparedGuideCurveTable* prepared,
        GuideCurveSamplingWork* work,
        float gain) {
    if (destination.empty()) {
        return;
    }
    int phase = 0;
    if (parameters.phaseOffsetLevel > 0.f) {
        const int size = destination.size();
        phase = (phaseOffsetFor(parameters, context) % size + size) % size;
    }

    // Noise and DC are added before gain, so only fold gain into an unmodulated copy.
    const bool additive = parameters.noiseLevel > 0.f || parameters.verticalOffsetLevel > 0.f;
    const bool copied = prepared != nullptr && prepared->copyTo(destination, phase, additive ? 1.f : gain);
    if (work != nullptr) {
        work->preparedCopies += copied ? 1 : 0;
        work->downsampleOperations += copied ? 0 : 1;
    }
    if (copied && !additive) {
        return;
    }
    if (!copied) {
        destination.downsampleFrom(table);
        if (phase != 0) {
            destination.withPhase(phase, phaseScratch.withSize(destination.size()));
        }
    }
    addNoise(destination, noise, parameters, context);
    addVerticalOffset(destination, noise, parameters, context);
    destination.mul(gain);
}
