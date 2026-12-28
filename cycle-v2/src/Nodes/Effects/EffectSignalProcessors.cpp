#include "Nodes/Effects/EffectSignalProcessors.h"

#include "Graph/NodeDefinition.h"
#include "Graph/NodeParameterMap.h"
#include "Nodes/ImpulseResponse/ImpulseResponseAnalysis.h"

#include <Algo/ConvReverb.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Audio/CycleDsp/ReverbKernel.h>
#include <Audio/CycleDsp/ReverbMix.h>
#include <Util/NumberUtils.h>

#include <algorithm>
#include <cmath>

namespace CycleV2 {

namespace {

bool reverbKernelParametersEqual(
        const CycleDsp::ReverbKernelConfiguration& first,
        const CycleDsp::ReverbKernelConfiguration& second) {
    return first.roomSize == second.roomSize
            && first.damping == second.damping
            && first.highPass == second.highPass
            && first.naturalDecay == second.naturalDecay;
}

}

std::shared_ptr<const IrConfiguration> IrSignalProcessor::buildConfiguration(
        const std::vector<NodeParameter>& parameters,
        const NodeModelStatePtr& model,
        const AudioSampleResource* directResource) {
    auto result = std::make_shared<IrConfiguration>();
    const NodeParameterMap parameterMap(parameters);
    result->enabled = parameterMap.boolValue("enabled", true);
    auto analysis = prepareImpulseResponseAnalysis(parameters, model, directResource);
    if (!analysis.has_value()) {
        return {};
    }
    result->impulse = std::move(analysis->filteredImpulse);
    result->postGain = CycleDsp::irPostGain(parameterMap.floatValue("post", 0.5f));
    return result;
}

const AudioSampleResource* IrSignalProcessor::directResource(
        const NodeGraph* graph,
        const String& nodeId) {
    if (graph == nullptr) {
        return nullptr;
    }
    const NodeAudioResourceBinding* binding = graph->findAudioResourceBinding(nodeId);
    if (binding == nullptr || binding->mode != "direct") {
        return nullptr;
    }
    return graph->findAudioResource(binding->resourceId);
}

String IrSignalProcessor::resourceConfigurationKey(
        const NodeGraph* graph,
        const String& nodeId) {
    if (graph == nullptr) {
        return {};
    }
    const NodeAudioResourceBinding* binding = graph->findAudioResourceBinding(nodeId);
    if (binding == nullptr) {
        return ":irResource=none";
    }
    String key = ":irResource=" + binding->resourceId + ":" + binding->mode;
    if (const auto* resource = directResource(graph, nodeId)) {
        key << ":sourceRate=" << String(resource->sampleRate, 9);
    }
    return key;
}

void IrSignalProcessor::prepareExecution(const AudioExecutionSpec& spec) {
    if (configuration == nullptr || spec.maximumFrameCount == 0) {
        return;
    }

    if (playbackSampleRate != spec.sampleRate) {
        playbackImpulse.clear();
        for (auto& channelConvolvers : convolvers) {
            channelConvolvers.invalidate();
        }
        if (!isSupportedImpulseResponseSampleRate(spec.sampleRate)) {
            playbackSampleRate = 0.;
            return;
        }
        if (spec.sampleRate == impulseResponseReferenceSampleRate) {
            playbackImpulse = configuration->impulse;
        } else {
            const int outputLength = jmax(1, (int) std::ceil(
                    (double) configuration->impulse.size() * spec.sampleRate / impulseResponseReferenceSampleRate));
            playbackImpulse = resampleImpulseResponse(configuration->impulse,
                    impulseResponseReferenceSampleRate, spec.sampleRate, outputLength);
            Buffer<float>(playbackImpulse.data(), (int) playbackImpulse.size())
                    .mul((float) (impulseResponseReferenceSampleRate / spec.sampleRate));
        }
        playbackSampleRate = spec.sampleRate;
    }
    prepareBlockConvolver(spec.maximumFrameCount);
    prepareTraversalConvolver(spec.maximumFrameCount);
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.prepareScratch(spec.maximumFrameCount);
    }
}

void IrSignalProcessor::adoptConfiguration(const PublishedNodeConfiguration& published) {
    if (published.revision == adoptedRevision || published.value == nullptr
            || published.value->role() != AudioModuleRole::ImpulseResponse) {
        return;
    }

    configuration = std::static_pointer_cast<const IrConfiguration>(published.value);
    playbackSampleRate = 0.;
    postGain = configuration->postGain;
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.invalidate();
    }
    adoptedRevision = published.revision;
}

void IrSignalProcessor::beginBlock(size_t frameCount) {
    ignoreUnused(frameCount);
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.beginBlock();
    }
}

void IrSignalProcessor::beginTraversalGrid(size_t, size_t rows) {
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.beginTraversal();
        prepareConvolver(channelConvolvers.traversal(), rows);
        channelConvolvers.markTraversalPrepared(rows);
    }
}

void IrSignalProcessor::endTraversalGrid() {
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.endTraversal();
    }
}

void IrSignalProcessor::processBuffer(
        Buffer<float> buffer,
        const SignalProcessPosition& position) {
    auto& channelConvolvers = convolvers[jmin(position.channel, (size_t) 1)];
    if (buffer.empty() || configuration == nullptr || playbackImpulse.empty()
            || channelConvolvers.active() == nullptr) {
        return;
    }

    Buffer<float> convolutionOutput = channelConvolvers.output((size_t) buffer.size());
    if (convolutionOutput.empty()) {
        return;
    }

    channelConvolvers.active()->process(
            buffer,
            convolutionOutput);

    VecOps::copy(convolutionOutput.get(), buffer.get(), buffer.size());

    buffer.mul(postGain);
}

void IrSignalProcessor::prepareBlockConvolver(size_t blockSize) {
    for (auto& channelConvolvers : convolvers) {
        if (configuration == nullptr || blockSize == 0
                || !channelConvolvers.blockNeedsPreparation(blockSize)) {
            continue;
        }
        prepareConvolver(channelConvolvers.block(), blockSize);
        channelConvolvers.markBlockPrepared(blockSize);
    }
}

void IrSignalProcessor::prepareTraversalConvolver(size_t rowCount) {
    for (auto& channelConvolvers : convolvers) {
        if (configuration == nullptr || rowCount == 0
                || !channelConvolvers.traversalNeedsPreparation(rowCount)) {
            continue;
        }
        prepareConvolver(channelConvolvers.traversal(), rowCount);
        channelConvolvers.markTraversalPrepared(rowCount);
    }
}

void IrSignalProcessor::prepareConvolver(
        BlockConvolver& convolver,
        size_t frameCount) {
    if (configuration == nullptr || playbackImpulse.empty() || frameCount == 0) {
        return;
    }

    convolver.init(
            NumberUtils::nextPower2((unsigned) frameCount),
            Buffer<float>(
                    playbackImpulse.data(),
                    (int) playbackImpulse.size()));
}

std::shared_ptr<const ReverbConfiguration> ReverbSignalProcessor::buildConfiguration(
        const std::vector<NodeParameter>& parameters,
        const ReverbConfiguration* previous) {
    auto result = std::make_shared<ReverbConfiguration>();
    const NodeParameterMap parameterMap(parameters);
    result->enabled = parameterMap.boolValue("enabled", true);
    result->width = jlimit(0.f, 1.f, parameterMap.floatValue("width", 1.f));
    result->wetLevel = CycleDsp::reverbWetLevel(parameterMap.floatValue("wet", 0.4f));

    CycleDsp::ReverbKernelConfiguration kernelConfiguration;
    kernelConfiguration.roomSize = CycleDsp::reverbSizeSnappedUnitValue(
            parameterMap.floatValue("size", 0.5f));
    kernelConfiguration.damping = CycleDsp::reverbDamping(
            parameterMap.floatValue("damp", 0.2f));
    kernelConfiguration.highPass = jlimit(
            0.f,
            1.f,
            parameterMap.floatValue("highPass", 0.05f));
    if (previous != nullptr && previous->kernel != nullptr
            && reverbKernelParametersEqual(
                    previous->kernel->parameters,
                    kernelConfiguration)) {
        result->kernel = previous->kernel;
        return result;
    }

    auto kernel = std::make_shared<ReverbKernelData>();
    kernel->parameters = kernelConfiguration;
    const size_t kernelLength = CycleDsp::reverbKernelLength(kernelConfiguration.roomSize);
    kernel->channels[0].assign(kernelLength, 0.f);
    kernel->channels[1].assign(kernelLength, 0.f);
    CycleDsp::buildReverbKernel(
            kernelConfiguration,
            { kernel->channels[0].data(), (int) kernel->channels[0].size() },
            { kernel->channels[1].data(), (int) kernel->channels[1].size() });
    result->kernel = std::move(kernel);
    return result;
}

void ReverbSignalProcessor::prepareExecution(const AudioExecutionSpec& spec) {
    if (configuration == nullptr || spec.maximumFrameCount == 0) {
        return;
    }

    prepareBlockConvolver(spec.maximumFrameCount);
    prepareTraversalConvolver(spec.maximumFrameCount);
    for (size_t channel = 0; channel < convolvers.size(); ++channel) {
        dryBuffers[channel].resize(spec.maximumFrameCount);
        mixBuffers[channel].resize(spec.maximumFrameCount);
        convolvers[channel].prepareScratch(spec.maximumFrameCount);
    }
}

void ReverbSignalProcessor::adoptConfiguration(const PublishedNodeConfiguration& published) {
    if (published.revision == adoptedRevision || published.value == nullptr
            || published.value->role() != AudioModuleRole::Reverb) {
        return;
    }

    const auto next = std::static_pointer_cast<const ReverbConfiguration>(published.value);
    const bool kernelChanged = configuration == nullptr || configuration->kernel != next->kernel;
    configuration = next;
    wetLevel = configuration->wetLevel;
    if (kernelChanged) {
        for (auto& channelConvolvers : convolvers) {
            channelConvolvers.invalidate();
        }
    }
    adoptedRevision = published.revision;
}

void ReverbSignalProcessor::beginBlock(size_t frameCount) {
    beginChannelBlock(1, frameCount);
}

void ReverbSignalProcessor::beginChannelBlock(size_t channelCount, size_t frameCount) {
    ignoreUnused(frameCount);
    activeChannelCount = std::min<size_t>(channelCount, 2);
    pendingWet = {};
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.beginBlock();
    }
}

void ReverbSignalProcessor::beginTraversalGrid(size_t, size_t rows) {
    beginChannelTraversalGrid(1, 0, rows);
}

void ReverbSignalProcessor::beginChannelTraversalGrid(
        size_t channelCount,
        size_t columns,
        size_t rows) {
    ignoreUnused(columns);
    activeChannelCount = std::min<size_t>(channelCount, 2);
    pendingWet = {};
    for (size_t channel = 0; channel < convolvers.size(); ++channel) {
        convolvers[channel].beginTraversal();
        prepareConvolver(channel, convolvers[channel].traversal(), rows);
        convolvers[channel].markTraversalPrepared(rows);
    }
}

void ReverbSignalProcessor::endTraversalGrid() {
    for (auto& channelConvolvers : convolvers) {
        channelConvolvers.endTraversal();
    }
}

void ReverbSignalProcessor::processBuffer(
        Buffer<float> buffer,
        const SignalProcessPosition& position) {
    const size_t channel = std::min<size_t>(position.channel, 1);
    auto& channelConvolvers = convolvers[channel];
    if (buffer.empty() || configuration == nullptr || configuration->kernel == nullptr
            || configuration->kernel->channels[channel].empty()
            || channelConvolvers.active() == nullptr) {
        return;
    }

    if ((size_t) buffer.size() > dryBuffers[channel].size()) {
        return;
    }

    Buffer<float> convolutionOutput = channelConvolvers.output((size_t) buffer.size());
    if (convolutionOutput.empty()) {
        return;
    }

    VecOps::copy(buffer.get(), dryBuffers[channel].data(), buffer.size());
    channelConvolvers.active()->process(
            buffer,
            convolutionOutput);
    convolutionOutput.copyTo(buffer);
    pendingWet[channel] = buffer;
    if (activeChannelCount == 1 || channel + 1 == activeChannelCount) {
        mixPendingBuffers((size_t) buffer.size());
    }
}

void ReverbSignalProcessor::prepareBlockConvolver(size_t blockSize) {
    for (size_t channel = 0; channel < convolvers.size(); ++channel) {
        if (configuration == nullptr || blockSize == 0
                || !convolvers[channel].blockNeedsPreparation(blockSize)) {
            continue;
        }
        prepareConvolver(channel, convolvers[channel].block(), blockSize);
        convolvers[channel].markBlockPrepared(blockSize);
    }
}

void ReverbSignalProcessor::prepareTraversalConvolver(size_t rowCount) {
    for (size_t channel = 0; channel < convolvers.size(); ++channel) {
        if (configuration == nullptr || rowCount == 0
                || !convolvers[channel].traversalNeedsPreparation(rowCount)) {
            continue;
        }
        prepareConvolver(channel, convolvers[channel].traversal(), rowCount);
        convolvers[channel].markTraversalPrepared(rowCount);
    }
}

void ReverbSignalProcessor::prepareConvolver(
        size_t channel,
        ConvReverb& convolver,
        size_t frameCount) {
    if (configuration == nullptr || frameCount == 0) {
        return;
    }

    const int headSize = NumberUtils::nextPower2((unsigned) frameCount);
    convolver.init(
            headSize,
            16 * headSize,
            Buffer<float>(
                    const_cast<float*>(configuration->kernel->channels[channel].data()),
                    (int) configuration->kernel->channels[channel].size()));
    dryBuffers[channel].resize(frameCount);
    mixBuffers[channel].resize(frameCount);
    convolvers[channel].prepareScratch(frameCount);
}

void ReverbSignalProcessor::mixPendingBuffers(size_t frameCount) {
    if (pendingWet[0].empty()) {
        return;
    }

    const auto* mixTargets = configuration->liveMix.get();
    const float width = mixTargets ? mixTargets->width : configuration->width;
    if (mixTargets) {
        wetLevel = mixTargets->wetLevel;
    }
    if (activeChannelCount == 1 || pendingWet[1].empty()) {
        Buffer<float> mix(mixBuffers[0].data(), (int) frameCount);
        CycleDsp::mixReverbMono(
                { dryBuffers[0].data(), (int) frameCount },
                pendingWet[0],
                mix,
                wetLevel);
        mix.copyTo(pendingWet[0]);
        return;
    }

    Buffer<float> leftMix(mixBuffers[0].data(), (int) frameCount);
    Buffer<float> rightMix(mixBuffers[1].data(), (int) frameCount);
    CycleDsp::mixReverbChannel(
            { dryBuffers[0].data(), (int) frameCount },
            pendingWet[0],
            pendingWet[1],
            leftMix,
            wetLevel,
            width);
    CycleDsp::mixReverbChannel(
            { dryBuffers[1].data(), (int) frameCount },
            pendingWet[1],
            pendingWet[0],
            rightMix,
            wetLevel,
            width);
    leftMix.copyTo(pendingWet[0]);
    rightMix.copyTo(pendingWet[1]);
}

std::shared_ptr<const EqualizerConfiguration> EqualizerSignalProcessor::buildConfiguration(
        const std::vector<NodeParameter>& parameters) {
    auto result = std::make_shared<EqualizerConfiguration>();
    const NodeParameterMap parameterMap(parameters);
    result->enabled = parameterMap.boolValue("enabled", true);
    for (int band = 0; band < CycleDsp::equalizerBandCount; ++band) {
        const String number(band + 1);
        result->gains[(size_t) band] = CycleDsp::equalizerGainDecibels(
                parameterMap.floatValue("band" + number + "Gain", 0.5f));
        result->frequencies[(size_t) band] = CycleDsp::equalizerFrequency(
                parameterMap.floatValue("band" + number + "Frequency", 0.5f));
    }
    return result;
}

EqualizerSignalProcessor::EqualizerSignalProcessor() : blockCore(2), traversalCore(2) {}

void EqualizerSignalProcessor::prepareExecution(const AudioExecutionSpec& spec) {
    sampleRate = std::max(1.0, spec.sampleRate);
    configure(blockCore);
    configure(traversalCore);
}

void EqualizerSignalProcessor::adoptConfiguration(
        const PublishedNodeConfiguration& published) {
    if (published.revision == adoptedRevision || published.value == nullptr
            || published.value->role() != AudioModuleRole::Equalizer) {
        return;
    }

    configuration = std::static_pointer_cast<const EqualizerConfiguration>(published.value);
    adoptedRevision = published.revision;
}

void EqualizerSignalProcessor::beginBlock(size_t) {
    processingTraversal = false;
}

void EqualizerSignalProcessor::beginTraversalGrid(size_t, size_t) {
    processingTraversal = true;
    traversalCore.clear();
}

void EqualizerSignalProcessor::processBuffer(
        Buffer<float> buffer,
        const SignalProcessPosition& position) {
    auto& core = processingTraversal ? traversalCore : blockCore;
    core.process((int) std::min<size_t>(position.channel, 1), buffer);
}

void EqualizerSignalProcessor::configure(CycleDsp::EqualizerCore& core) {
    if (configuration == nullptr) {
        return;
    }

    for (int band = 0; band < CycleDsp::equalizerBandCount; ++band) {
        core.configureBand(
                band,
                sampleRate,
                configuration->frequencies[(size_t) band],
                configuration->gains[(size_t) band]);
    }
}

}
