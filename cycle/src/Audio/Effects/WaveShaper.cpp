#include <App/AppConstants.h>
#include <App/SingletonRepo.h>

#include "WaveShaper.h"
#include "../../Util/CycleEnums.h"

Waveshaper::Waveshaper(SingletonRepo* repo) :
        Effect          (repo, "Waveshaper")
    ,   waveform        (*this, repo)
    ,   preamp          (1.f)
    ,   postamp         (1.f)
    ,   parameterState  (*this, fallbackAudioLock) {
}

void Waveshaper::init() {
    const auto& constants = repo->get<AppConstants>("AppConstants");
    prepare(constants.getAppConstant(Constants::MaxBufferSize),
            constants.getAppConstant(Constants::MaxCyclePeriod),
            constants.getRealAppConstant(Constants::WaveshaperPadding));
    auto& library = repo->get<MeshLibrary>("MeshLibrary");
    meshSubscription.reset();
    meshSubscription = library.subscribe(*this);
    setMeshAndUpdate(library.getEffectiveMesh(LayerGroups::GroupWaveshaper));
}

Waveshaper::ResourceRasterizer::ResourceRasterizer(Waveshaper& owner, SingletonRepo* repo) :
        FXRasterizer (repo, "WaveshaperRasterizer")
    ,   owner        (owner) {
}

void Waveshaper::ResourceRasterizer::performUpdate(UpdateType updateType) {
    const juce::ScopedLock audio(*owner.audioLock);
    const juce::ScopedLock resource(owner.resourceMutex);
    FXRasterizer::performUpdate(updateType);
}

void Waveshaper::ResourceRasterizer::updateGeometry() {
    const juce::ScopedLock audio(*owner.audioLock);
    const juce::ScopedLock resource(owner.resourceMutex);
    FXRasterizer::updateGeometry();
}

void Waveshaper::ResourceRasterizer::updateWaveform() {
    const juce::ScopedLock audio(*owner.audioLock);
    const juce::ScopedLock resource(owner.resourceMutex);
    FXRasterizer::updateWaveform();
}

void Waveshaper::ResourceRasterizer::reset() {
    const juce::ScopedLock audio(*owner.audioLock);
    const juce::ScopedLock resource(owner.resourceMutex);
    FXRasterizer::reset();
}

void Waveshaper::prepare(int maxBlockSize, int maxCyclePeriod, float newPadding) {
    const juce::ScopedLock audio(*audioLock);
    padding = newPadding;
    rampBuffer.resize(maxBlockSize * maxOversampleFactor);
    oversampleBuffers.resize(maxBlockSize * maxOversampleFactor);
    graphicOversampleBuf.resize(maxCyclePeriod / 2 * maxOversampleFactor);
    oversamplers.clear();

    // Two audio histories and one graphic history reuse the mature oversampler.
    for (int index = 0; index < 3; ++index) {
        auto* oversampler = new Oversampler(16);
        oversampler->setOversampleFactor(1);
        oversampler->setMemoryBuffer(index == graphicOvspIndex ? graphicOversampleBuf : oversampleBuffers);
        oversamplers.add(oversampler);
    }
    applyOversampleFactor(parameterState.oversampleFactor());
}

void Waveshaper::bindAudioLock(juce::CriticalSection& lock) {
    audioLock = &lock;
    parameterState.bindCommandLock(lock);
}

bool Waveshaper::setEnabled(bool enabled, bool refreshTransfer) {
    const juce::ScopedLock audio(*audioLock);
    const bool changed = parameterState.setEnabled(enabled);
    if (enabled && refreshTransfer) {
        rasterizeTable();
    }
    return changed;
}

Rasterization::SnapshotView Waveshaper::renderProduct() const {
    const juce::ScopedLock resource(resourceMutex);
    return waveform.snapshotView();
}

bool Waveshaper::usesMesh(const Mesh* expected) const {
    const juce::ScopedLock resource(resourceMutex);
    return waveform.getMesh() == expected;
}

void Waveshaper::bindMeshLocked(Mesh* mesh) {
    waveform.cleanUp();
    waveform.setMesh(mesh);
}

void Waveshaper::bindMesh(Mesh* mesh) {
    const juce::ScopedLock audio(*audioLock);
    const juce::ScopedLock resource(resourceMutex);
    bindMeshLocked(mesh);
}

void Waveshaper::setMeshAndUpdate(Mesh* mesh) {
    const juce::ScopedLock audio(*audioLock);
    const juce::ScopedLock resource(resourceMutex);
    bindMeshLocked(mesh);
    if (mesh != nullptr && mesh->getNumVerts() > 0) {
        waveform.performUpdate(Update);
        rasterizeTable();
    } else {
        clearTable();
    }
}

void Waveshaper::effectiveMeshChanged(int layerGroup, Mesh* mesh) {
    if (layerGroup == LayerGroups::GroupWaveshaper) {
        setMeshAndUpdate(mesh);
    }
}

void Waveshaper::effectiveMeshChanged(int layerGroup, Mesh* mesh, MeshLibrary::ChangeCause cause) {
    if (layerGroup == LayerGroups::GroupWaveshaper && cause == MeshLibrary::ChangeCause::PreparedContent
            && usesMesh(mesh)) {
        return;
    }
    effectiveMeshChanged(layerGroup, mesh);
}

void Waveshaper::updateDspSync() {
    const juce::ScopedLock audio(*audioLock);
    const juce::ScopedLock resource(resourceMutex);
    waveform.performUpdate(Update);
    if (isEnabled()) {
        rasterizeTable();
    }
}

void Waveshaper::rasterizeTable() {
    const juce::ScopedLock audio(*audioLock);
    const juce::ScopedLock resource(resourceMutex);
    transfer.rasterizeFrom(waveform.sampler(), padding);
}

void Waveshaper::clearTable() {
    const juce::ScopedLock audio(*audioLock);
    transfer.clearTable();
}

void Waveshaper::processBuffer(AudioSampleBuffer& audioBuffer) {
    int numSamples = audioBuffer.getNumSamples();

    if (numSamples == 0) {
        return;
    }

    for (int i = 0; i < audioBuffer.getNumChannels(); ++i) {
        Buffer<Float32> buffer(audioBuffer, i);

        oversamplers[i]->startOversamplingBlock(buffer);

        preamp.maybeApplyRamp(rampBuffer.withSize(buffer.size()), buffer, 0.5);
        buffer.add(0.5f);
        buffer.clip(0.f, 1.f);

        transfer.applyLookup(buffer);

        oversamplers[i]->stopOversamplingBlock();
        postamp.maybeApplyRamp(rampBuffer.withSize(buffer.size()), buffer);
    }
}

void Waveshaper::processVertexBuffer(Buffer<Float32> outputBuffer) {
    bool doOversample = doesGraphicOversample();

    if (doOversample) {
        oversamplers[graphicOvspIndex]->startOversamplingBlock(outputBuffer);
    }

    int oversampSize = outputBuffer.size();

    outputBuffer.mul((float) preamp.getTargetValue()).add(0.5f);
    outputBuffer.clip(0.f, 1.f);

    transfer.applyLookup(outputBuffer.withSize(oversampSize));

    if (doOversample) {
        oversamplers[graphicOvspIndex]->stopOversamplingBlock();
    }

    // keep the range to -0.5..0.5
    outputBuffer.mul((float) postamp.getTargetValue() * 0.5f);
}

bool Waveshaper::doesGraphicOversample() {
    // Graphics columns are independent visualization slices, not continuous audio.
    // Running the audio oversampler here can introduce render-only wall artifacts.
    return false;
}

bool Waveshaper::doParamChange(int param, double value, bool doFurtherUpdate) {
    return parameterState.setParameter(param, value, doFurtherUpdate);
}

bool Waveshaper::applyParameter(int param, double value, bool doFurtherUpdate) {
    switch (param) {
        case Postamp: return postamp.setTargetValue(calcPostamp(value));
        case Preamp: return preamp.setTargetValue(calcPreamp(value));
        default: break;
    }

    return true;
}

void Waveshaper::audioThreadUpdate() {
    if (pendingOversampleFactor > 0) {
        for (int i = 0; i < graphicOvspIndex; ++i) {
            oversamplers[i]->setOversampleFactor(pendingOversampleFactor);
        }

        pendingOversampleFactor = -1;
    }
}

void Waveshaper::setPendingOversampleFactor(int factor) {
    parameterState.setOversampleFactor(factor);
}

void Waveshaper::applyOversampleFactor(int factor) {
    if (!oversamplers.isEmpty()) {
        oversamplers[graphicOvspIndex]->setOversampleFactor(factor);
    }
    pendingOversampleFactor = factor;
}

int Waveshaper::getOversampleFactor() const {
    return parameterState.oversampleFactor();
}

void Waveshaper::clearGraphicDelayLine() {
    oversamplers[graphicOvspIndex]->resetDelayLine();
}

int Waveshaper::getLatencySamples() {
    return (isEnabled() && oversamplers[graphicOvspIndex]->getOversampleFactor() > 1)
               ? oversamplers[graphicOvspIndex]->getLatencySamples()
               : 0;
}

void Waveshaper::updateSmoothedParameters(int deltaSamples) {
    postamp.update(deltaSamples);
    preamp.update(deltaSamples);
}

void Waveshaper::updateParametersToTarget() {
    postamp.updateToTarget();
    preamp.updateToTarget();
}

bool Waveshaper::isEnabled() const {
    return parameterState.isEnabled();
}
