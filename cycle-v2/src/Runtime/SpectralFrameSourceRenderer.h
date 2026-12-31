#pragma once

#include <Array/Buffer.h>
#include <Audio/CycleDsp/SourceRenderPerformance.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Obj/MorphPosition.h>

#include <memory>
#include <vector>

namespace CycleV2 {

class PreparedCycleEnvelopeBank;
struct PreparedOscillatorProcessContext;
struct GraphExecutionPlan;
struct GraphExecutionStep;

struct SpectralFrameSourceRenderRequest {
    int frameSize {};
    int midiNote {};
    int activeHarmonicCount {};
    size_t blockSampleOffset {};
    double voiceSamplePosition {};
    size_t elapsedSamples {};
    bool refreshTimeSource { true };
    const PreparedOscillatorProcessContext* context {};
    const PreparedCycleEnvelopeBank* cycleEnvelopes {};
    Random* random {};
    const CycleDsp::SpectralFrameCapture* capture {};
    CycleDsp::SourceRenderPerformance* performance {};
    Buffer<float> phaseHarmonicScale;
};

class SpectralFrameSourceRenderer {
public:
    virtual ~SpectralFrameSourceRenderer() = default;

    static std::unique_ptr<SpectralFrameSourceRenderer> create(
            const GraphExecutionPlan& plan,
            const GraphExecutionStep& step,
            int maximumFrameSize,
            const PreparedCycleEnvelopeBank* envelopes = nullptr,
            int laneCount = 1);

    bool hasVariants() const { return !variants.empty(); }
    int variantFor(int lane) const { return variants[(size_t) lane].owner; }
    void copyVariant(int lane, Buffer<float> left, Buffer<float> right);

    virtual void reset() = 0;
    virtual void setVoiceLifecycleSeeds(
            uint32_t timeSeed,
            uint32_t magnitudeSeed,
            uint32_t phaseSeed) = 0;
    enum class FrameResult { Rendered, Held };
    virtual FrameResult render(
            const SpectralFrameSourceRenderRequest& request,
            Buffer<float> left,
            Buffer<float> right) = 0;
    virtual bool isTimeSource() const = 0;
    virtual bool hasActiveSpectralMesh() const = 0;

protected:
    struct Variant {
        float position {};
        int owner {};
        Buffer<float> samples;
    };

    void prepareVariants(int buffer, int laneCount, int capacity);
    template<typename Render>
    void renderPositions(const PreparedCycleEnvelopeBank& envelopes,
            const MorphPosition& morph, int count, Render render);
    void retainDistinctOutputs(int count);

    int scratchBuffer { -1 };
    std::vector<Variant> variants;
    std::vector<float> storage;
};

}
