#pragma once

#include <atomic>
#include <memory>

#include <Algo/ConvReverb.h>
#include <Algo/Oversampler.h>
#include <App/MeshLibrary.h>
#include <App/Transforms.h>
#include <Array/Buffer.h>
#include <Array/ScopedAlloc.h>
#include <Array/StereoBuffer.h>
#include <Audio/AudioHub.h>
#include <Audio/CycleDsp/IrModel.h>
#include <Audio/PitchedSample.h>
#include <Audio/SmoothedParameter.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Thread/PendingAction.h>

#include "AudioEffect.h"
#include "IrModellerProducts.h"
#include "IrModellerState.h"

class IrModeller :
        public Effect
    ,   public AudioHub::SettingListener
    ,   public MeshLibrary::Listener
    ,   private IrModellerState::Sink {
    class ConvState;

public:
    enum {
        Length = IrModellerState::Length,
        Postamp = IrModellerState::Postamp,
        Highpass = IrModellerState::Highpass,
        numTubeParams = IrModellerState::parameterSize
    };
    enum PendingUpdate { impulseSize, convSize, blockSize, rasterize, unloadWav, prefilterChg };

    // Borrowed legacy resource access is control-side, never a save/codec gate.
    class ResourceAccess {
    public:
        explicit ResourceAccess(const IrModeller& owner);

    private:
        juce::ScopedLock audio;
        juce::ScopedLock resources;
    };

    explicit IrModeller(SingletonRepo* repo);
    ~IrModeller() override;

    void init() override;
    void bindAudioLock(juce::CriticalSection& lock);
    void bindMeshLibrary(MeshLibrary& library);
    // Pointer-only prebinding preserves owning raw products until the original
    // full cleanup/bind/request phase in setMeshAndUpdate.
    void bindMesh(Mesh* mesh);
    void setMeshAndUpdate(Mesh* mesh);
    bool usesMesh(const Mesh* expected) const;
    void effectiveMeshChanged(int group, Mesh* mesh) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void updateDspSync();

    IrModellerState& parameters() { return parameterState; }
    const IrModellerState& parameters() const { return parameterState; }
    bool setParameter(int index, double value, bool doFurtherUpdate = true);
    bool setEnabled(bool value, bool refreshImpulse = false);
    bool willBeEnabled() const;
    bool isEnabled() const override;
    bool isWavLoaded() const;
    bool isUsingWave() const { return usingWavFile; }
    int getConvBufferSize() const { return convBufferSize; }
    int getLatencySamples() const { return willBeEnabled() ? convBufferSize : 0; }
    // Requested length may differ from the deferred audio preparation and the clamped slider.
    int commandedImpulseLength() const;
    int getImpulseLength() { return audio.impulse.size(); }

    // Stable legacy modeller handoff; decoding uses loadWaveSource/loadWaveFile.
    // Mutable sample borrowing requires ResourceAccess and goes away with the old modeller interaction.
    PitchedSample& getWrapper() { return wavImpulse; }
    int loadWaveSource(const juce::String& path);
    int loadWaveFile(const juce::String& path);
    void doPostWaveLoad();
    void trimWave();
    void doPostDeconvolve(int size);
    void audioFileModelled();

    // Delete this mutable borrow with legacy Interactor injection. Runtime clients use
    // gated virtual updates; any nonvirtual FX writer requires ResourceAccess.
    // New consumers use owner commands and published products, never mutable FX state.
    FXRasterizer& rasterizer() { return graphicRasterizer; }
    Updateable& rasterizerUpdates() { return graphicRasterizer; }
    Rasterization::SnapshotView renderProduct() const;
    std::shared_ptr<const IrModellerGraphicProduct> graphicProduct() const;
    std::shared_ptr<const IrModellerWaveProduct> waveProduct() const;
    Buffer<float> getMagnitudes() { return graphic.fft.getMagnitudes(); }
    Buffer<float> getGraphicImpulse() { return graphic.impulse; }

    void processVertexBuffer(Buffer<Float32> buffer);
    void processBuffer(AudioSampleBuffer& buffer) override;
    void audioThreadUpdate() override;
    void updateGraphicConvState(int graphicRes, bool force);
    void updateSmoothedParameters(int deltaSamples);
    void updateParametersToTarget();
    // Serialized inactive resource work, not audio-host activation. Unprepared
    // convolvers use the configured IR work block; prepared host blocks remain intact.
    void prepareInactiveResourceUpdates();
    void checkForPendingUpdates();
    bool doParamChange(int param, double value, bool doFurtherUpdate) override;
    void setMesh(Mesh* mesh);
    void setGraphicImpulseLength(int length);
    void rasterizeImpulseDirect();
    void rasterizeGraphicImpulse();
    void setPendingAction(PendingUpdate type, int value = -1);
    void initGraphicVars();
    void cleanUp();
    void resetIndices();
    void clearGraphicOverlaps();

    static int calcLength(double value) { return CycleDsp::irImpulseLength(value); }
    static double calcKnobValue(int length) { return CycleDsp::irImpulseLengthValue(length); }
    static double calcPostamp(double value) { return CycleDsp::irPostGain(value); }
    static double calcPrefilt(double value) { return CycleDsp::irPrefilterAmount(value); }

private:
    class ResourceRasterizer final : public FXRasterizer {
    public:
        ResourceRasterizer(IrModeller& owner, SingletonRepo* repo);
        void performUpdate(UpdateType type) override;
        void updateGeometry() override;
        void updateWaveform() override;
        void reset() override;

    private:
        IrModeller& owner;
    };

    class ConvState {
    public:
        ScopedAlloc<Float32> memory;
        int blockSize { 1 };
        Buffer<float> impulse;
        Buffer<float> rawImpulse;
        Buffer<float> levels;
        Transform fft;
    };

    bool applyParameter(int index, double value, bool doFurtherUpdate) override;
    bool applyDspParameter(int param, double value);
    int restoreWaveFile(const juce::String& path) override;
    void bindMeshLocked(Mesh* mesh);
    void refreshLibraryBinding();
    void publishGraphicProduct();
    void publishWaveProduct();
    void filterImpulse(ConvState& channel);
    void rasterizeImpulse(Buffer<float> impulse, FXRasterizer& waveform, bool isAudioThread);
    void unloadWave();
    void setImpulseLength(ConvState& state, int length);
    void setAudioImpulseLength(int length);
    void setAudioBlockSize(int size);
    void setConvBufferSize(int size);
    void calcPrefiltLevels(Buffer<float> buffer);

    juce::CriticalSection fallbackAudioLock;
    juce::CriticalSection* audioLock { &fallbackAudioLock };
    mutable juce::CriticalSection resourceMutex;
    float padding { CycleDsp::irDomainPadding };

    SmoothedParameter postamp;
    SmoothedParameter prefilt;
    bool usingWavFile {};
    std::atomic<bool> enabled { false };
    int convBufferSize { 512 };

    ScopedAlloc<float> outputMem;
    StereoBuffer output;
    ConvState audio;
    ConvState graphic;
    BlockConvolver convolvers[2];
    BlockConvolver graphicConv;
    ScopedAlloc<float> oversampleMemory;
    Oversampler oversampler;
    FXRasterizer audioThdRasterizer;
    ResourceRasterizer graphicRasterizer;
    PitchedSample wavImpulse;
    IrModellerState parameterState;
    std::shared_ptr<const IrModellerGraphicProduct> publishedGraphic;
    std::shared_ptr<const IrModellerWaveProduct> publishedWave;

    Array<PendingAction*> pendingActions;
    PendingActionValue<int> unloadWavAction;
    PendingActionValue<int> convSizeAction;
    PendingActionValue<int> impulseSizeAction;
    PendingActionValue<int> blockSizeAction;
    PendingActionValue<int> prefiltAction;
    PendingActionValue<bool> rasterizeAction;

    bool libraryBound {};
    juce::WeakReference<MeshLibrary> meshLibrary;
    std::unique_ptr<MeshLibrary::ListenerSubscription> meshSubscription;

    friend class ConvTest;
    JUCE_DECLARE_NON_COPYABLE(IrModeller)
};
