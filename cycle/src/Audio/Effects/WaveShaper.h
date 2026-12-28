#pragma once

#include <memory>

#include <Algo/Oversampler.h>
#include <App/MeshLibrary.h>
#include <Array/ScopedAlloc.h>
#include <Audio/SmoothedParameter.h>
#include <Audio/WaveshaperTransfer.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Util/NumberUtils.h>

#include "AudioEffect.h"
#include "WaveshaperState.h"

class Waveshaper :
        public Effect
    ,   public MeshLibrary::Listener
    ,   private WaveshaperState::Sink {
public:
    enum { Preamp, Postamp, numWaveshaperParams };
    enum { tableResolution = WaveshaperTransfer::tableResolution };
    static constexpr int maxOversampleFactor = 8;

    explicit Waveshaper(SingletonRepo* repo);

    void init() override;
    void prepare(int maxBlockSize, int maxCyclePeriod, float padding);
    // Composition-time binding; processing and mesh edits retain the engine audio lock.
    void bindAudioLock(juce::CriticalSection& lock);

    WaveshaperState& parameters() { return parameterState; }
    const WaveshaperState& parameters() const { return parameterState; }
    bool setEnabled(bool enabled, bool refreshTransfer = false);
    bool isEnabled() const override;
    void setPendingOversampleFactor(int factor);
    int getOversampleFactor() const;
    int getLatencySamples();

    // Legacy EffectPanel/Interactor borrowing only. Remove this mutable boundary
    // with those presenters; new presentation reads the immutable render product.
    FXRasterizer& rasterizer() { return waveform; }
    Updateable& rasterizerUpdates() { return waveform; }
    Rasterization::SnapshotView renderProduct() const;
    bool usesMesh(const Mesh* expected) const;
    void bindMesh(Mesh* mesh);
    void setMeshAndUpdate(Mesh* mesh);
    void effectiveMeshChanged(int layerGroup, Mesh* mesh) override;
    void effectiveMeshChanged(int layerGroup, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void updateDspSync();
    void rasterizeTable();
    void clearTable();

    bool doesGraphicOversample();
    void processBuffer(AudioSampleBuffer& audioBuffer) override;
    void processVertexBuffer(Buffer<Float32> outputBuffer);
    void updateSmoothedParameters(int deltaSamples);
    void updateParametersToTarget();
    bool doParamChange(int param, double value, bool doFurtherUpdate) override;
    void audioThreadUpdate() override;
    void clearGraphicDelayLine();

    void linInterpTable(float& value) { value = transfer.lookup(value); }
    static double calcPostamp(double value) { return NumberUtils::fromDecibels(45 * (2 * value - 1)); }
    static double calcPreamp(double value) { return calcPostamp(value); }

private:
    // Ownership/synchronization translation only; FXRasterizer remains the sole
    // geometry and waveform implementation, including its update-type cadence.
    class ResourceRasterizer final : public FXRasterizer {
    public:
        ResourceRasterizer(Waveshaper& owner, SingletonRepo* repo);
        void performUpdate(UpdateType updateType) override;
        void updateGeometry() override;
        void updateWaveform() override;
        void reset() override;

    private:
        Waveshaper& owner;
    };

    void bindMeshLocked(Mesh* mesh);
    bool applyParameter(int index, double value, bool doFurtherUpdate) override;
    void applyOversampleFactor(int factor) override;

    static constexpr int graphicOvspIndex = 2;
    int pendingOversampleFactor { 1 };
    float padding { 0.125f };

    juce::CriticalSection fallbackAudioLock;
    juce::CriticalSection* audioLock { &fallbackAudioLock };
    mutable juce::CriticalSection resourceMutex;

    ScopedAlloc<Float32> rampBuffer;
    ScopedAlloc<Float32> graphicOversampleBuf;
    ScopedAlloc<Float32> oversampleBuffers;
    OwnedArray<Oversampler> oversamplers;
    ResourceRasterizer waveform;
    WaveshaperTransfer transfer;
    SmoothedParameter preamp;
    SmoothedParameter postamp;
    WaveshaperState parameterState;
    std::unique_ptr<MeshLibrary::ListenerSubscription> meshSubscription;
};
