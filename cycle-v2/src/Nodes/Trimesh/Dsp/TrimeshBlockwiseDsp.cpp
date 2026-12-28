#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"

#include "Nodes/Trimesh/Model/TrimeshMeshDeltaOverlay.h"

#include <Curve/Curve.h>
#include <Curve/HarmonicCurveTable.h>
#include <Curve/Mesh/Vertex.h>
#include <Util/LogRegions.h>

namespace CycleV2 {

namespace {

void ensureCurveTable() {
    if (Curve::table == nullptr) {
        Curve::calcTable();
    }
}

Rasterization::PointScalingMode scalingModeForDomain(
        PortDomain domain,
        bool bipolar) {
    if (domain == PortDomain::TimeSignal
            || domain == PortDomain::SpectralPhaseSignal
            || bipolar) {
        return Rasterization::PointScalingMode::Bipolar;
    }

    return Rasterization::PointScalingMode::Unipolar;
}

}

void TrimeshBlockwiseDsp::prepare(
        Mesh* meshToRender,
        const MorphPosition& morphPosition,
        int axis,
        bool shouldWrap,
        PortDomain domain) {
    prepareRasterization(
            meshToRender,
            morphPosition,
            axis,
            shouldWrap,
            domain,
            0);
}

void TrimeshBlockwiseDsp::prepareRasterization(
        Mesh* meshToRender,
        const MorphPosition& morphPosition,
        int axis,
        bool shouldWrap,
        PortDomain domain,
        int noiseSeedOffset) {
    preparedDomain = domain;
    setMesh(meshToRender);
    setMorphPosition(morphPosition);
    setPrimaryViewAxis(axis);
    setCyclic(shouldWrap);
    ensureCurveTable();
    configureGuideCurveSeeds(domain);
    rasterizePrepared(noiseSeed + noiseSeedOffset);
}

void TrimeshBlockwiseDsp::setMesh(Mesh* meshToRender) {
    mesh = meshToRender;
}

void TrimeshBlockwiseDsp::setDeltaOverlay(
        std::shared_ptr<const TrimeshMeshDeltaOverlay> overlay) {
    deltaOverlay = std::move(overlay);
}

void TrimeshBlockwiseDsp::setMorphPosition(const MorphPosition& morphPosition) {
    morph = morphPosition;
}

void TrimeshBlockwiseDsp::setPrimaryViewAxis(int axis) {
    primaryViewAxis = axis;
}

void TrimeshBlockwiseDsp::setCyclic(bool shouldWrap) {
    cyclic = shouldWrap;
}

void TrimeshBlockwiseDsp::setBipolar(bool shouldUseBipolarScaling) {
    bipolar = shouldUseBipolarScaling;
}

void TrimeshBlockwiseDsp::setGuideCurveProvider(GuideCurveProvider* provider) {
    guideCurveProvider = provider;
    rasterizer.setGuideCurveProvider(provider);
}

void TrimeshBlockwiseDsp::setVoiceLifecycleSeed(
        uint32_t seed,
        int guideSeedCount) {
    voiceLifecycleSeed = seed;
    voiceGuideSeedCount = guideSeedCount;
    hasVoiceLifecycleSeed = true;
    configureGuideCurveSeeds(preparedDomain);
}

void TrimeshBlockwiseDsp::rasterizePrepared(
        int noiseSeed, Rasterization::WaveformBakeWork* work, int intervalSampleCount) {
    this->noiseSeed = noiseSeed;
    if (mesh != nullptr && mesh->hasEnoughCubesForCrossSection()) {
        auto request = createRequest(preparedDomain);
        request.waveformWork = work;
        request.intervalSampleCount = intervalSampleCount;
        if (deltaOverlay != nullptr) {
            rasterizer.renderWaveform(
                    { *mesh, request, 0.f },
                    [this](VertCube* cube) { return deltaOverlay->resolve(cube); });
        } else {
            rasterizer.renderWaveform({ *mesh, request, 0.f });
        }
    }
}

void TrimeshBlockwiseDsp::setFrequencyMidiNote(int midiNote) {
    frequencyMidiNote = midiNote;
}

void TrimeshBlockwiseDsp::prepareSampling(size_t maximumFrameCount) {
    LogRegions::prepareDefaultRegions();
    frequencyPositions.resize(maximumFrameCount);
    cachedFrequencyPositionCount = 0;
}

void TrimeshBlockwiseDsp::configureGuideCurveSeeds(PortDomain domain) {
    if (guideCurveProvider == nullptr) {
        return;
    }

    const auto* snapshot = dynamic_cast<const GuideCurveSnapshotProvider*>(guideCurveProvider);
    const int guideCount = voiceGuideSeedCount >= 0
            ? voiceGuideSeedCount
            : snapshot != nullptr
                    ? snapshot->size()
                    : Rasterization::GuideCurveOffsetSeeds::capacity;
    const uint32_t stableSeed = GuideCurveSnapshotProvider::visualizationSeed(domain);
    const auto seed = hasVoiceLifecycleSeed
            ? Rasterization::GuideCurveSeed::voiceLifecycle(voiceLifecycleSeed)
            : Rasterization::GuideCurveSeed::visualization(stableSeed);
    rasterizer.updateOffsetSeeds(
            guideCount,
            GuideCurveProvider::tableSize,
            seed);
    noiseSeed = (int) (seed.value % GuideCurveProvider::tableSize);
}

void TrimeshBlockwiseDsp::renderCycle(
        size_t frameCount,
        PortDomain domain,
        ChannelLayout channelLayout,
        SignalPayload& output) {
    prepare(mesh, morph, primaryViewAxis, cyclic, domain);
    renderPrepared(frameCount, domain, channelLayout, output);
}

void TrimeshBlockwiseDsp::renderCycleWithNoiseSeedOffset(
        size_t frameCount,
        PortDomain domain,
        ChannelLayout channelLayout,
        SignalPayload& output,
        int noiseSeedOffset) {
    prepareRasterization(
            mesh,
            morph,
            primaryViewAxis,
            cyclic,
            domain,
            noiseSeedOffset);
    renderPrepared(frameCount, domain, channelLayout, output);
}

void TrimeshBlockwiseDsp::renderPrepared(
        size_t frameCount,
        PortDomain domain,
        ChannelLayout channelLayout,
        SignalPayload& output) {
    preparedDomain = domain;
    output.block.samples.resize(frameCount);
    output.domain = domain;
    output.channelLayout = channelLayout;

    if (frameCount == 0) {
        return;
    }

    Buffer<float> primary = outputBuffer(output);
    primary.zero();

    if (mesh != nullptr && mesh->hasEnoughCubesForCrossSection()) {
        sampleOutput(primary);
    }

    if (output.isStereo()) {
        output.secondaryBlock.samples.resize(frameCount);
        primary.copyTo({
                output.secondaryBlock.samples.data(),
                (int) output.secondaryBlock.samples.size()
        });
    }
}

void TrimeshBlockwiseDsp::renderCycleInto(Buffer<float> output, PortDomain domain) {
    prepare(mesh, morph, primaryViewAxis, cyclic, domain);
    renderPreparedInto(output);
}

void TrimeshBlockwiseDsp::renderCycleWithNoiseSeedOffsetInto(
        Buffer<float> output,
        PortDomain domain,
        int noiseSeedOffset) {
    prepareRasterization(
            mesh,
            morph,
            primaryViewAxis,
            cyclic,
            domain,
            noiseSeedOffset);
    renderPreparedInto(output);
}

void TrimeshBlockwiseDsp::renderHarmonicsWithNoiseSeedOffsetInto(
        Buffer<float> output,
        PortDomain domain,
        int noiseSeedOffset) {
    prepareRasterization(
            mesh,
            morph,
            primaryViewAxis,
            cyclic,
            domain,
            noiseSeedOffset);
    renderPreparedHarmonicsInto(output);
}

void TrimeshBlockwiseDsp::renderPreparedInto(Buffer<float> output) {
    output.zero();
    if (output.empty() || mesh == nullptr || !mesh->hasEnoughCubesForCrossSection()) {
        return;
    }

    sampleOutput(output);
}

void TrimeshBlockwiseDsp::renderPreparedHarmonicsInto(
        Buffer<float> output,
        Buffer<int> segmentHints) {
    output.zero();
    if (output.empty()
            || mesh == nullptr
            || !mesh->hasEnoughCubesForCrossSection()
            || (preparedDomain != PortDomain::SpectralMagnitudeSignal
                    && preparedDomain != PortDomain::SpectralPhaseSignal)) {
        return;
    }

    const int regionSize = LogRegionMapping(frequencyMidiNote).regionSize();
    const int harmonicCount = jmin(regionSize, output.size());
    auto positions = frequencyPositionsFor(regionSize);
    rasterizer.sampler().sampleAtIntervals(
            positions.withSize(harmonicCount),
            output.withSize(harmonicCount),
            segmentHints);
}

Rasterization::RasterizationRequest TrimeshBlockwiseDsp::createRequest(
        PortDomain domain) const {
    Rasterization::RasterizationRequest request;
    if (domain == PortDomain::TimeSignal) {
        request.harmonicCurves = &HarmonicCurveTable::get();
    }
    const bool spectral = domain == PortDomain::SpectralMagnitudeSignal
            || domain == PortDomain::SpectralPhaseSignal;
    request.dimensionCount = dimensionCount;
    request.twoDimensionalPlane = MorphDimensions::Plane::YellowRed;
    request.preparedSlice = staticSlice;
    request.cyclic = cyclic;
    request.xMinimum = cyclic || spectral ? -0.05f : 0.f;
    request.xMaximum = cyclic || spectral ? 1.05f : 1.f;
    request.morph = morph;
    request.primaryViewDimension = primaryViewAxis;
    request.scalingMode = scalingModeForDomain(domain, bipolar);
    request.calcDepthDimensions = false;
    request.prepareIntegrals = false;
    request.lowResCurves = false;
    request.interpolateCurves = domain == PortDomain::SpectralPhaseSignal;
    request.noiseSeed = noiseSeed;
    return request;
}

void TrimeshBlockwiseDsp::sampleOutput(Buffer<float> dest) {
    const bool spectral = preparedDomain == PortDomain::SpectralMagnitudeSignal
            || preparedDomain == PortDomain::SpectralPhaseSignal;
    const Buffer<float> positions = spectral
            ? frequencyPositionsFor(dest.size())
            : Buffer<float>();

    auto sampler = rasterizer.sampler();
    if (!positions.empty()) {
        if (positions.size() >= dest.size()) {
            sampler.sampleAtIntervals(positions, dest);
        }
        return;
    }
    if (!sampler.isSampleable()) {
        return;
    }

    const float delta = dest.size() > 0 ? 1.f / (float) dest.size() : 0.f;
    int currentIndex = sampler.initialIndex();

    for (int i = 0; i < dest.size(); ++i) {
        const float phase = (float) i * delta;

        if (sampler.isSampleableAt(phase)) {
            dest[i] = sampler.sampleAt(phase, currentIndex);
        }
    }
}

Buffer<float> TrimeshBlockwiseDsp::frequencyPositionsFor(int size) {
    Buffer<float> legacyPositions = LogRegions::getDefaultRegion(
            frequencyMidiNote);
    if (legacyPositions.size() == size) {
        return legacyPositions;
    }

    if ((int) frequencyPositions.size() < size) {
        frequencyPositions.resize((size_t) size);
        cachedFrequencyPositionCount = 0;
    }

    Buffer<float> positions(frequencyPositions.data(), size);
    if (cachedFrequencyMidiNote != frequencyMidiNote
            || cachedFrequencyPositionCount != size) {
        LogRegionMapping(frequencyMidiNote).fillDisplayUnits(positions);
        cachedFrequencyMidiNote = frequencyMidiNote;
        cachedFrequencyPositionCount = size;
    }
    return positions;
}

Buffer<float> TrimeshBlockwiseDsp::outputBuffer(SignalPayload& output) const {
    return { output.block.samples.data(), (int) output.block.samples.size() };
}

}
