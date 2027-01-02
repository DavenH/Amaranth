#pragma once

#include "Graph/GraphCompiler.h"
#include "Runtime/PreparedOscillatorRegion.h"
#include "Runtime/OscillatorGuideRandom.h"
#include "Runtime/PreparedCycleEnvelopeBank.h"
#include "Runtime/SpectralFrameSourceRenderer.h"
#include "Runtime/SpectralFrameTransformStage.h"

#include <Array/ScopedAlloc.h>

#include <array>
#include <memory>
#include <vector>

namespace CycleV2 {

struct SpectralFrameSet {
    using StereoFrame = std::array<Buffer<float>, 2>;

    const StereoFrame& forLane(int lane) const {
        return frames[(size_t) owners[frames.size() == 1 ? 0 : (size_t) lane]];
    }

    std::vector<StereoFrame> frames;
    std::vector<int> owners;
};

class SpectralOscillatorFrameRenderer {
public:
    explicit SpectralOscillatorFrameRenderer(SpectralFrameTransformStage& transforms) :
            transformStage(transforms) {}

    static bool supports(
            const GraphExecutionPlan& plan,
            const OscillatorRegionPlan& region);

    bool prepare(
            const GraphExecutionPlan& plan,
            const OscillatorRegionPlan& region,
            int maximumFrameSize,
            const std::vector<NodeAudioProcessor*>& processors = {},
            int laneCount = 1,
            const String& pitchEnvelopeNodeId = {},
            int timeOversampling = 1);
    void reset();
    void applyLifecycleEvent(const NoteLifecycleEvent& event);
    bool renderFrame(
            int frameSize,
            int midiNote,
            Buffer<float> left,
            Buffer<float> right);
    bool renderFrame(
            int frameSize,
            int midiNote,
            const PreparedOscillatorProcessContext& context,
            size_t blockSampleOffset,
            double voiceSamplePosition,
            size_t elapsedSamples,
            Buffer<float> left,
            Buffer<float> right,
            bool refreshTimeSources = true,
            SpectralFrameSet* targets = nullptr,
            const CycleDsp::UnisonVoiceLayout* playbackLanes = nullptr);
    bool envelopeLayoutChanged() const { return !cycleEnvelopes.matchesSpectralLayout(preparedLaneCount); }
    bool hasVaryingScratch() const { return !varyingSources.empty(); }
    size_t frameRenderCount() const { return renderCount; }
    bool hasPitchEnvelope() const { return cycleEnvelopes.hasPitchEnvelope(); }
    float pitchEnvelopeValue(int laneIndex) const {
        return cycleEnvelopes.pitchValue(laneIndex);
    }

private:
    enum class OperationType {
        TimeTrimesh,
        SpectralTrimesh,
        SpectralLayer,
        Fft,
        Ifft,
        Add,
        Multiply
    };

    struct HeldSpectra {
        const SpectralFrameSourceRenderer* source {};
        std::vector<float> storage;

        bool restore(int lane, bool held, StereoBuffer magnitude, StereoBuffer phase);
        void save(int lane, Buffer<float> magnitude, Buffer<float> phase);
    };

    struct Operation {
        OperationType type { OperationType::TimeTrimesh };
        PortDomain outputDomain { PortDomain::TimeSignal };
        int leftInput { -1 };
        int rightInput { -1 };
        SpectralMagnitudeTransfer leftTransfer;
        SpectralMagnitudeTransfer rightTransfer;
        std::array<int, 2> outputs { -1, -1 };
        std::unique_ptr<SpectralFrameSourceRenderer> source;
        std::unique_ptr<HeldSpectra> heldSpectra;
        float pan { 0.5f };
        bool multiplicative {};
    };

    bool renderFrameInternal(
            int frameSize,
            int midiNote,
            const PreparedOscillatorProcessContext* context,
            size_t blockSampleOffset,
            double voiceSamplePosition,
            size_t elapsedSamples,
            Buffer<float> left,
            Buffer<float> right,
            bool refreshTimeSources,
            SpectralFrameSet* targets = nullptr,
            const CycleDsp::UnisonVoiceLayout* playbackLanes = nullptr);
    void renderRecipe(
            Transform& forwardTransform,
            Transform& inverseTransform,
            SpectralFrameSourceRenderRequest request,
            StereoBuffer output,
            int lane);
    void reconstruct(
            Transform& transform,
            const Operation& operation,
            StereoBuffer output,
            const SpectralFrameSourceRenderRequest& request);
    int playbackLimit(
            const PreparedOscillatorProcessContext& context,
            const CycleDsp::UnisonVoiceLayout& lanes,
            size_t offset,
            int available) const;
    int matchingLane(int lane) const;
    static int valueCount(PortDomain domain, int frameSize);
    Buffer<float> slot(int slotIndex, int channel, int valueCount);
    void prepareFrameRandom(const PreparedOscillatorProcessContext* context);

    int preparedLaneCount { 1 };
    int maximumFrameSize {};
    int timeOversampling { 1 };
    int playbackHarmonics {};
    int slotStride {};
    std::vector<int> slotOffsets;
    int outputSlot { -1 };
    bool hasSpectralMesh {};
    size_t renderCount {};
    std::vector<Operation> operations;
    std::vector<SpectralFrameSourceRenderer*> varyingSources;
    PreparedCycleEnvelopeBank cycleEnvelopes;
    SpectralFrameTransformStage& transformStage;
    ScopedAlloc<float> slotMemory;
    std::vector<uint8_t> heldSourceSlots;
    ScopedAlloc<float> magnitudeScratch;
    ScopedAlloc<float> phaseScratch;
    ScopedAlloc<float> phaseHarmonicScale;
    OscillatorGuideRandom guideRandom;
};

}
