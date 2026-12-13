#pragma once

#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>
#include <Obj/MorphPosition.h>
#include <Curve/Rasterization/PreparedMeshSlice.h>

#include <vector>
#include <memory>

#include "Runtime/NodeAudioProcessor.h"
#include "Nodes/Guide/GuideCurveSnapshotProvider.h"

class Mesh;

namespace CycleV2 {

class TrimeshMeshDeltaOverlay;

struct TrimeshConfiguration final : public INodeDspConfiguration {
    AudioModuleRole role() const override { return processorRole; }

    AudioModuleRole processorRole { AudioModuleRole::MeshSource };
    std::shared_ptr<const Mesh> mesh;
    std::shared_ptr<const TrimeshMeshDeltaOverlay> deltaOverlay;
    MorphPosition morph { 0.5f, 0.5f, 0.5f };
    int primaryViewAxis { Vertex::Time };
    int dimensionCount { 3 };
    std::shared_ptr<const Rasterization::PreparedMeshSlice> staticSlice;
    float gain { 1.f };
    float range { 0.5f };
    bool phaseVelocity {};
    bool enabled { true };
    bool bipolar {};
    bool scratchSourceEnabled { true };
    std::shared_ptr<GuideCurveSnapshotProvider> guideCurveProvider;
    size_t guideAssignmentCount {};
};

class TrimeshBlockwiseDsp {
public:
    void prepare(
            Mesh* meshToRender,
            const MorphPosition& morphPosition,
            int axis,
            bool shouldWrap,
            PortDomain domain);
    void prepareSampling(size_t maximumFrameCount);
    void setDimensionality(int count, const Rasterization::PreparedMeshSlice* prepared = nullptr) {
        dimensionCount = count;
        staticSlice = prepared;
    }
    void setMesh(Mesh* meshToRender);
    void setDeltaOverlay(std::shared_ptr<const TrimeshMeshDeltaOverlay> overlay);
    void setMorphPosition(const MorphPosition& morphPosition);
    void setPrimaryViewAxis(int axis);
    void setCyclic(bool shouldWrap);
    void setBipolar(bool shouldUseBipolarScaling);
    void setGuideCurveProvider(GuideCurveProvider* provider);
    void setVoiceLifecycleSeed(uint32_t seed, int guideSeedCount = -1);
    void rasterizePrepared(
            int noiseSeed,
            Rasterization::WaveformBakeWork* work = nullptr,
            int intervalSampleCount = 0);
    void setFrequencyMidiNote(int midiNote);

    void renderCycle(
            size_t frameCount,
            PortDomain domain,
            ChannelLayout channelLayout,
            SignalPayload& output);
    void renderCycleWithNoiseSeedOffset(
            size_t frameCount,
            PortDomain domain,
            ChannelLayout channelLayout,
            SignalPayload& output,
            int noiseSeedOffset);
    void renderPrepared(
            size_t frameCount,
            PortDomain domain,
            ChannelLayout channelLayout,
            SignalPayload& output);
    void renderCycleInto(Buffer<float> output, PortDomain domain);
    void renderCycleWithNoiseSeedOffsetInto(
            Buffer<float> output,
            PortDomain domain,
            int noiseSeedOffset);
    void renderHarmonicsWithNoiseSeedOffsetInto(
            Buffer<float> output,
            PortDomain domain,
            int noiseSeedOffset);
    void renderPreparedInto(Buffer<float> output);
    // Index zero is the first authored harmonic; DC is owned by the FFT boundary.
    void renderPreparedHarmonicsInto(Buffer<float> output);

private:
    void prepareRasterization(
            Mesh* meshToRender,
            const MorphPosition& morphPosition,
            int axis,
            bool shouldWrap,
            PortDomain domain,
            int noiseSeedOffset);
    void configureGuideCurveSeeds(PortDomain domain);
    Rasterization::RasterizationRequest createRequest(PortDomain domain) const;
    void sampleOutput(Buffer<float> output);
    void sampleOutputAtPositions(
            Buffer<float> output,
            Buffer<float> positions);
    Buffer<float> frequencyPositionsFor(int size);
    Buffer<float> outputBuffer(SignalPayload& output) const;

    int dimensionCount { 3 };
    const Rasterization::PreparedMeshSlice* staticSlice {};
    bool cyclic { true };
    bool bipolar {};
    int frequencyMidiNote { 48 };
    int cachedFrequencyMidiNote { -1 };
    int cachedFrequencyPositionCount {};
    int primaryViewAxis { Vertex::Time };
    PortDomain preparedDomain { PortDomain::TimeSignal };
    MorphPosition morph { 0.5f, 0.5f, 0.5f };
    std::vector<float> frequencyPositions;
    Rasterization::TrilinearMeshRasterizer rasterizer;
    GuideCurveProvider* guideCurveProvider {};
    Mesh* mesh {};
    std::shared_ptr<const TrimeshMeshDeltaOverlay> deltaOverlay;
    bool hasVoiceLifecycleSeed {};
    uint32_t voiceLifecycleSeed {};
    int voiceGuideSeedCount { -1 };
    int noiseSeed { -1 };
};

}
