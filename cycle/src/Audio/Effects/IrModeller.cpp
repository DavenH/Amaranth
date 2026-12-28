#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>
#include <Audio/CycleDsp/IrModel.h>
#include <Util/Util.h>

#include "IrModeller.h"
#include "../../Util/CycleEnums.h"

IrModeller::IrModeller(SingletonRepo* repo) :
        Effect             (repo, "IrModeller")
    ,   postamp            (1.f)
    ,   output             (2)
    ,   oversampleMemory   (2 * calcLength(1.0))
    ,   oversampler        (8)
    ,   audioThdRasterizer (repo, "ImpulseRasterizerAudioThd")
    ,   graphicRasterizer  (*this, repo)
    ,   parameterState     (*this, fallbackAudioLock)
    ,   unloadWavAction    (unloadWav)
    ,   convSizeAction     (convSize)
    ,   impulseSizeAction  (impulseSize)
    ,   blockSizeAction    (blockSize)
    ,   prefiltAction      (prefilterChg)
    ,   rasterizeAction    (rasterize) {
    setConvBufferSize(convBufferSize);
    audioThdRasterizer.setScalingMode(FXRasterizer::Bipolar);

    prefilt.setSmoothingActivity(false);
    oversampler.setMemoryBuffer(oversampleMemory);
    oversampler.setOversampleFactor(2);

    pendingActions.add(&blockSizeAction);
    pendingActions.add(&impulseSizeAction);
    pendingActions.add(&convSizeAction);
    pendingActions.add(&unloadWavAction);
    pendingActions.add(&prefiltAction);
    pendingActions.add(&rasterizeAction);
}

IrModeller::~IrModeller() {
    meshSubscription.reset();
    cleanUp();
    wavImpulse.clear();
}

void IrModeller::init() {
    padding = static_cast<float>(repo->get<AppConstants>("AppConstants")
            .getRealAppConstant(Constants::IrModellerPadding));
    bindMeshLibrary(repo->get<MeshLibrary>("MeshLibrary"));
}

IrModeller::ResourceAccess::ResourceAccess(const IrModeller& owner) :
        audio     (*owner.audioLock)
    ,   resources (owner.resourceMutex) {
}

IrModeller::ResourceRasterizer::ResourceRasterizer(IrModeller& owner, SingletonRepo* repo) :
        FXRasterizer (repo, "IrModellerUIRasterizer")
    ,   owner        (owner) {
}

void IrModeller::ResourceRasterizer::performUpdate(UpdateType type) {
    const ResourceAccess access(owner);
    owner.refreshLibraryBinding();
    FXRasterizer::performUpdate(type);
}

void IrModeller::ResourceRasterizer::updateGeometry() {
    const ResourceAccess access(owner);
    owner.refreshLibraryBinding();
    FXRasterizer::updateGeometry();
}

void IrModeller::ResourceRasterizer::updateWaveform() {
    const ResourceAccess access(owner);
    owner.refreshLibraryBinding();
    FXRasterizer::updateWaveform();
}

void IrModeller::ResourceRasterizer::reset() {
    const ResourceAccess access(owner);
    owner.refreshLibraryBinding();
    FXRasterizer::reset();
}

void IrModeller::bindAudioLock(juce::CriticalSection& lock) {
    audioLock = &lock;
    parameterState.bindCommandLock(lock);
}

void IrModeller::bindMeshLibrary(MeshLibrary& library) {
    const ResourceAccess access(*this);
    meshSubscription.reset();
    meshLibrary = &library;
    libraryBound = true;
    meshSubscription = library.subscribe(*this);
    setMeshAndUpdate(library.getEffectiveMesh(LayerGroups::GroupIrModeller));
}

void IrModeller::refreshLibraryBinding() {
    if (libraryBound && meshLibrary == nullptr) {
        bindMeshLocked(nullptr);
        libraryBound = false;
    }
}

void IrModeller::bindMeshLocked(Mesh* mesh) {
    graphicRasterizer.setMesh(mesh);
    audioThdRasterizer.setMesh(mesh);
}

void IrModeller::bindMesh(Mesh* mesh) {
    const ResourceAccess access(*this);
    bindMeshLocked(mesh);
}

bool IrModeller::usesMesh(const Mesh* expected) const {
    const juce::ScopedLock resource(resourceMutex);
    return graphicRasterizer.getMesh() == expected && audioThdRasterizer.getMesh() == expected;
}

void IrModeller::setMeshAndUpdate(Mesh* mesh) {
    const ResourceAccess access(*this);
    graphicRasterizer.cleanUp();
    bindMeshLocked(mesh);
    if (mesh != nullptr) {
        setPendingAction(rasterize);
    }
}

void IrModeller::effectiveMeshChanged(int group, Mesh* mesh) {
    if (group == LayerGroups::GroupIrModeller) {
        setMeshAndUpdate(mesh);
    }
}

void IrModeller::effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) {
    if (group == LayerGroups::GroupIrModeller && cause == MeshLibrary::ChangeCause::PreparedContent
            && usesMesh(mesh)) {
        return;
    }
    effectiveMeshChanged(group, mesh);
}

void IrModeller::updateDspSync() {
    const ResourceAccess access(*this);
    refreshLibraryBinding();
    if (auto* library = meshLibrary.get()) {
        setMesh(library->getEffectiveMesh(LayerGroups::GroupIrModeller));
    }
    setPendingAction(rasterize);
}

Rasterization::SnapshotView IrModeller::renderProduct() const {
    const juce::ScopedLock resource(resourceMutex);
    return graphicRasterizer.snapshotView();
}

std::shared_ptr<const IrModellerGraphicProduct> IrModeller::graphicProduct() const {
    return std::atomic_load(&publishedGraphic);
}

std::shared_ptr<const IrModellerWaveProduct> IrModeller::waveProduct() const {
    return std::atomic_load(&publishedWave);
}

void IrModeller::publishGraphicProduct() {
    std::shared_ptr<const IrModellerGraphicProduct> product =
            std::make_shared<IrModellerGraphicProduct>(graphic.impulse, graphic.fft.getMagnitudes());
    std::atomic_store(&publishedGraphic, std::move(product));
}

void IrModeller::publishWaveProduct() {
    std::shared_ptr<const IrModellerWaveProduct> product =
            std::make_shared<IrModellerWaveProduct>(wavImpulse.audio.left);
    std::atomic_store(&publishedWave, std::move(product));
}

int IrModeller::loadWaveSource(const juce::String& path) {
    const ResourceAccess access(*this);
    const int result = wavImpulse.load(path);
    if (result >= 0) {
        parameterState.setWavePath(path);
    }
    return result;
}

int IrModeller::loadWaveFile(const juce::String& path) {
    const ResourceAccess access(*this);
    const int result = loadWaveSource(path);
    if (result >= 0) {
        doPostWaveLoad();
    }
    return result;
}

int IrModeller::restoreWaveFile(const juce::String& path) {
    const ResourceAccess access(*this);
    const int result = wavImpulse.load(path);
    if (result >= 0) {
        doPostWaveLoad();
    }
    return result;
}

bool IrModeller::setParameter(int index, double value, bool doFurtherUpdate) {
    return parameterState.setParameter(index, value, doFurtherUpdate).dspSignificant;
}

bool IrModeller::setEnabled(bool value, bool refreshImpulse) {
    const ResourceAccess access(*this);
    const bool changed = parameterState.setEnabled(value);
    if (value && refreshImpulse) {
        setPendingAction(rasterize);
    }
    return changed;
}

bool IrModeller::willBeEnabled() const {
    return parameterState.desiredEnabled();
}

bool IrModeller::isEnabled() const {
    return enabled.load(std::memory_order_relaxed);
}

bool IrModeller::isWavLoaded() const {
    return parameterState.isWaveLoaded();
}

int IrModeller::commandedImpulseLength() const {
    return calcLength(parameterState.commandValue(Length));
}

void IrModeller::doPostWaveLoad() {
    const ResourceAccess access(*this);
    trimWave();
    const int greaterPow2 = Arithmetic::getNextPow2((float) wavImpulse.size());
    parameterState.setParameter(Length, calcKnobValue(greaterPow2));
    usingWavFile = true;
    publishWaveProduct();
    parameterState.setWaveLoaded(true);
    setPendingAction(rasterize);
}

void IrModeller::doPostDeconvolve(int size) {
    const ResourceAccess access(*this);
    usingWavFile = false;

    rasterizeAction.trigger();
}

void IrModeller::trimWave() {
    const ResourceAccess access(*this);
    bool silent {};
    const int newSize = CycleDsp::irTrimmedSampleCount(wavImpulse.audio.left, &silent);
    if (silent) {
        juce::Logger::writeToLog("Wave file is silent");
    }
    if (newSize < wavImpulse.audio.size()) {
        wavImpulse.audio.left.resize(newSize);
        wavImpulse.audio.right.resize(newSize);
    }
}

void IrModeller::rasterizeImpulseDirect() {
    const ResourceAccess access(*this);
    refreshLibraryBinding();
    rasterizeImpulse(audio.rawImpulse, audioThdRasterizer, true);
    filterImpulse(audio);

    for (auto& conv : convolvers) {
        conv.init(conv.getBlockSize(), audio.impulse);
    }
}

void IrModeller::rasterizeGraphicImpulse() {
    const ResourceAccess access(*this);
    refreshLibraryBinding();
    Buffer<float> impulse = graphic.rawImpulse;

    if (impulse.empty()) {
        return;
    }

    if (usingWavFile) {
        int wavSize = wavImpulse.audio.size();
        int maxSamples = jmin(wavSize, impulse.size());

        Buffer<float> channel = wavImpulse.audio.left;
        channel.copyTo(impulse);

        if (maxSamples < impulse.size()) {
            impulse.offset(maxSamples).zero();
        }
    } else {
        FXRasterizer* waveform = &graphicRasterizer;
        if (!waveform->canRasterizeWaveform()) {
            return;
        }

        rasterizeImpulse(impulse, *waveform, false);
    }

    filterImpulse(graphic);

    if (graphicConv.getBlockSize() > 0) {
        graphicConv.init(graphicConv.getBlockSize(), graphic.impulse);
    }
    publishGraphicProduct();
}

void IrModeller::filterImpulse(ConvState& chan) {
    bool isGraphic = (&chan == &graphic);

    Buffer<float> levelBuff = isGraphic ? graphic.levels : audio.levels;
    CycleDsp::applyIrFrequencyPrefilter(
            chan.rawImpulse,
            chan.impulse,
            levelBuff,
            prefilt.getTargetValue() > 0.f,
            chan.fft);

    if (isGraphic) {
        Buffer<float> mags = chan.fft.getMagnitudes();
        Arithmetic::applyLogMapping(mags, 1000);
        mags.threshLT(0.f).mul(0.99f / mags.max());
    }
}

void IrModeller::rasterizeImpulse(
        Buffer<float> impulse,
        FXRasterizer& waveform,
        bool isAudioThread) {
    if (impulse.empty()) {
        return;
    }

    if (!usingWavFile) {
        if (!waveform.canRasterizeWaveform()) {
            return;
        }

        waveform.renderWaveformOnly();
        if (!isAudioThread) {
            waveform.publishCurrentResult();
        }

        double delta = (1.f - padding) / double(impulse.size() - 1);
        double phase = padding;

        if (isAudioThread) {
            CycleDsp::rasterizeIrImpulse(waveform.sampler(), impulse, oversampler, phase);
        } else {
            (void) waveform.sampler().sampleWithInterval(impulse, delta, phase);
        }

        if (!waveform.isBipolar()) {
            impulse.mul(2.f).add(-1.f);
        }

    } else {
        Buffer<float> wavBuff = wavImpulse.audio.left;
        int maxSamples = jmin(wavBuff.size(), impulse.size());

        wavBuff.copyTo(impulse);

        if (maxSamples < impulse.size()) {
            impulse.offset(maxSamples).zero();
        }
    }
}

void IrModeller::audioThreadUpdate() {
    checkForPendingUpdates();
}

void IrModeller::processBuffer(AudioSampleBuffer& buffer) {
    if (audio.impulse.empty()) {
        return;
    }

    int numSamples = buffer.getNumSamples();
    jassert(numSamples <= audio.blockSize);

    if (numSamples == 0) {
        return;
    }

    StereoBuffer input(buffer);

    for (int i = 0; i < buffer.getNumChannels(); ++i) {
        output[i].zero();
        convolvers[i].process(input[i], output[i]);
        output[i].mul(postamp).copyTo(input[i]);
    }
}

void IrModeller::initGraphicVars() {
}

void IrModeller::prepareInactiveResourceUpdates() {
    const ResourceAccess access(*this);
    const bool hasQueuedHostBlock = bufferSizeAction.isPending() && bufferSizeAction.getValue() > 1;
    if (!hasQueuedHostBlock && (convolvers[0].getBlockSize() <= 0 || convolvers[1].getBlockSize() <= 0)) {
        bufferSizeChanged(convBufferSize);
    }
    checkForPendingUpdates();
}

void IrModeller::checkForPendingUpdates() {
    const ResourceAccess access(*this);
    refreshLibraryBinding();
    const bool desired = parameterState.desiredEnabled();
    const bool oldEnabled = enabled.exchange(desired, std::memory_order_relaxed);

    if (oldEnabled != desired) {
        resetIndices();
    }

    if (bufferSizeAction.isPending()) {
        setAudioBlockSize(bufferSizeAction.getValue());
        bufferSizeAction.dismiss();
    }

    if (sampleRateAction.isPending()) {
        sampleRateAction.dismiss();
    }

    if (rareSamplerateAction.isPending()) {
        rareSamplerateAction.dismiss();
    }

    for (int i = 0; i < pendingActions.size(); ++i) {
        PendingAction* action = pendingActions.getReference(i);

        if (action->isPending()) {
            switch (action->getId()) {
                case impulseSize:
                    setAudioImpulseLength(impulseSizeAction.getValue());
                    break;
                case convSize:
                    setConvBufferSize(convSizeAction.getValue());
                    break;
                case blockSize:
                    setAudioBlockSize(blockSizeAction.getValue());
                    break;

                case rasterize: {
                    audioThdRasterizer.renderWaveformOnly();
                    rasterizeImpulseDirect();
                    break;
                }

                case unloadWav:
                    unloadWave();
                    break;

                case prefilterChg:
                    calcPrefiltLevels(audio.levels);
                    filterImpulse(audio);
                    convolvers[0].init(convolvers[0].getBlockSize(), audio.impulse);
                    convolvers[1].init(convolvers[1].getBlockSize(), audio.impulse);
                    break;
                default: throw std::invalid_argument("Illegal IrModeller state: " + std::to_string(action->getId()));
            }
        }

        action->dismiss();
    }
}

void IrModeller::processVertexBuffer(Buffer<Float32> inputBuffer) {
    const ResourceAccess access(*this);
    if (!graphic.impulse.empty()) {
        jassert(graphicConv.getBlockSize() > 0);
        graphicConv.process(inputBuffer, inputBuffer);
    }

    inputBuffer.mul((float) postamp.getTargetValue());
}

void IrModeller::cleanUp() {
}

void IrModeller::setImpulseLength(ConvState& state, int length) {
    if (length == 0) {
        return;
    }

    bool sizeChanged = length != state.impulse.size();

    if (sizeChanged) {
        state.memory.resize(2 * length + length / 2);
        state.memory.zero();

        state.rawImpulse = state.memory.place(length);
        state.impulse = state.memory.place(length);
        state.levels = state.memory.place(length / 2);

        state.fft.allocate(length, Transform::DivFwdByN, true);
        if (&state == &graphic) {
            std::atomic_store(&publishedGraphic, std::shared_ptr<const IrModellerGraphicProduct>());
        }

        calcPrefiltLevels(state.levels);
    }

    if (&state == &audio) {
        rasterizeImpulseDirect();
    } else {
        rasterizeGraphicImpulse();
    }
}

void IrModeller::setAudioImpulseLength(int length) {
    setImpulseLength(audio, length);
}

void IrModeller::setGraphicImpulseLength(int length) {
    const ResourceAccess access(*this);
    setImpulseLength(graphic, length);
}

void IrModeller::clearGraphicOverlaps() {
}

void IrModeller::setPendingAction(PendingUpdate type, int value) {
    const ResourceAccess access(*this);
    switch (type) {
        case impulseSize:
            setGraphicImpulseLength(value);
            impulseSizeAction.setValueAndTrigger(value);
            break;

        case blockSize:
            blockSizeAction.setValueAndTrigger(value);
            break;

        case convSize:
            convSizeAction.setValueAndTrigger(value);
            break;

        case unloadWav:
            usingWavFile = false;
            setGraphicImpulseLength(calcLength(parameterState.commandValue(Length)));
            rasterizeGraphicImpulse();
            unloadWavAction.trigger();
            break;

        case rasterize:
            rasterizeGraphicImpulse();
            rasterizeAction.trigger();
            break;

        case prefilterChg:
            calcPrefiltLevels(graphic.levels);
            prefiltAction.trigger();
            break;
    }
}

void IrModeller::setMesh(Mesh* mesh) {
    const ResourceAccess access(*this);
    audioThdRasterizer.setMesh(mesh);
}

void IrModeller::setConvBufferSize(int newConvBufSize) {
    convBufferSize = newConvBufSize;
}

void IrModeller::setAudioBlockSize(int size) {
    if (Util::assignAndWereDifferent(audio.blockSize, size)) {
        outputMem.ensureSize(size * 2);

        output.left = outputMem.place(size);
        output.right = outputMem.place(size);

        for (auto& convolver : convolvers) {
            convolver.init(size, audio.impulse);
        }

    }
}

void IrModeller::resetIndices() {
}

void IrModeller::unloadWave() {
    wavImpulse.clear();

    usingWavFile = false;
    parameterState.setWaveLoaded(false);
    std::atomic_store(&publishedWave, std::shared_ptr<const IrModellerWaveProduct>());

    setAudioImpulseLength(calcLength(parameterState.commandValue(Length)));
    rasterizeImpulse(audio.rawImpulse, audioThdRasterizer, true);
    filterImpulse(audio);
}

void IrModeller::updateGraphicConvState(int graphicRes, bool force) {
    const ResourceAccess access(*this);
    if (graphicRes < 0) {
        return;
    }

    if (Util::assignAndWereDifferent(graphic.blockSize, graphicRes) || force) {
        graphicConv.init(graphicRes, graphic.impulse);
    }
}

bool IrModeller::doParamChange(int param, double value, bool doFurtherUpdate) {
    return setParameter(param, value, doFurtherUpdate);
}

bool IrModeller::applyParameter(int index, double value, bool doFurtherUpdate) {
    const ResourceAccess access(*this);
    const bool changed = applyDspParameter(index, value) && doFurtherUpdate;
    if (changed) {
        setPendingAction(rasterize);
    }
    return changed;
}

bool IrModeller::applyDspParameter(int param, double value) {
    switch (param) {
        case Length: {
            int oldLength = audio.impulse.size();
            int length = calcLength(value);

            // Preserve the mature applied-length comparison and pending-update cadence.
            if (oldLength == length) {
                return false;
            }

            setPendingAction(impulseSize, length);

            return true;
        }

        case Postamp:
            return postamp.setTargetValue(static_cast<float>(calcPostamp(value)));

        case Highpass: {
            bool changed = prefilt.setTargetValue(static_cast<float>(value));

            if (changed) {
                setPendingAction(prefilterChg);
            }

            return changed;
        }
        default:
            throw std::invalid_argument("Illegal param: " + std::to_string(param));
    }

    return true;
}

void IrModeller::updateSmoothedParameters(int deltaSamples) {
    postamp.update(deltaSamples);
}

void IrModeller::updateParametersToTarget() {
    postamp.updateToTarget();
}

void IrModeller::audioFileModelled() {
    const ResourceAccess access(*this);
    usingWavFile = false;
    publishWaveProduct();
    parameterState.setWaveLoaded(true);
    rasterizeAction.trigger();
}

void IrModeller::calcPrefiltLevels(Buffer<float> buffer) {
    CycleDsp::buildIrPrefilterLevels(buffer, prefilt.getTargetValue());
}
