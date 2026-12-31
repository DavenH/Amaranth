#include "Runtime/GraphAudioExecutor.h"
#include "Runtime/AudioProcessContextUtils.h"
#include "Runtime/AudioPerformanceMetrics.h"
#include "Runtime/ProbeExecutionScope.h"
#include "Nodes/Control/ModulationTriple.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace CycleV2 {

namespace {

const CompiledVoiceContext* voiceContextForRegion(
        const GraphExecutionPlan& plan,
        const OscillatorRegionPlan& region) {
    const auto found = std::find_if(
            plan.voiceContexts.begin(),
            plan.voiceContexts.end(),
            [&](const CompiledVoiceContext& context) {
                return context.nodeId == region.voiceContextNodeId;
            });
    return found != plan.voiceContexts.end() ? &*found : nullptr;
}

int maximumCycleSamplesFor(
        double sampleRate,
        const CompiledVoiceContext& context) {
    const auto& lanes = context.lanes;
    float lowestDetune = context.liveLanes ? -CycleDsp::maximumUnisonDetuneCents
                                          : std::numeric_limits<float>::max();
    for (int laneIndex = 0; laneIndex < lanes.order; ++laneIndex) {
        lowestDetune = std::min(lowestDetune, lanes[laneIndex].detuneCents);
    }
    const double lowestPitch = CycleDsp::UnisonCore::pitchSemitonesForUnitValue(0.01);
    const double lowestFrequency = CycleDsp::UnisonCore::frequencyForMidiPitch(
            lowestPitch,
            lowestDetune);
    return (int) std::ceil(sampleRate / lowestFrequency) + 1;
}

template<class PreparedVoiceType>
bool oscillatorPreparationMatches(
        const GraphExecutionPlan& plan,
        const PreparedVoiceType& voice,
        const AudioExecutionSpec& spec,
        const std::vector<uint8_t>* activeSteps) {
    if (voice.plan != &plan
            || voice.maximumFrameCount != spec.maximumFrameCount
            || voice.traversalColumnCount != spec.traversalColumnCount
            || voice.sampleRate != spec.sampleRate
            || voice.oscillatorRegionByStep.size() != plan.steps.size()) {
        return false;
    }
    if (activeSteps != nullptr) {
        size_t position = 0;
        for (size_t step = 0; step < activeSteps->size(); ++step) {
            if ((*activeSteps)[step] == 0) {
                continue;
            }
            if (position == voice.stepIndices.size() || voice.stepIndices[position++] != step) {
                return false;
            }
        }
        if (position != voice.stepIndices.size()) {
            return false;
        }
    }
    const auto supportedRegionCount = std::count_if(
            plan.oscillatorRegions.begin(),
            plan.oscillatorRegions.end(),
            [&](const auto& region) {
                return supportsPreparedOscillatorRegion(plan, region);
            });
    if ((size_t) supportedRegionCount != voice.oscillatorRegions.size()) {
        return false;
    }
    return std::all_of(
            voice.oscillatorRegions.begin(),
            voice.oscillatorRegions.end(),
            [&](const auto& prepared) {
                if (prepared == nullptr
                        || prepared->planRegionIndex < 0
                        || prepared->planRegionIndex >= (int) plan.oscillatorRegions.size()) {
                    return false;
                }
                const auto& region = plan.oscillatorRegions[
                        (size_t) prepared->planRegionIndex];
                if (prepared->configurationRevisions.size() != region.stepIndices.size()) {
                    return false;
                }
                for (size_t operationIndex = 0;
                        operationIndex < region.stepIndices.size();
                        ++operationIndex) {
                    if (prepared->configurationRevisions[operationIndex]
                            != plan.steps[(size_t) region.stepIndices[operationIndex]]
                                       .configuration.revision) {
                        return false;
                    }
                }
                return true;
            });
}

}

GraphAudioResult GraphAudioExecutor::process(
        const NodeGraph& graph,
        const GraphExecutionPlan& plan,
        size_t frameCount) const {
    AudioVoiceContext voice;
    voice.events.push_back({ NoteLifecycleType::NoteOn, 0, voice.voiceIndex });
    return process(graph, plan, frameCount, {}, std::move(voice));
}

GraphAudioResult GraphAudioExecutor::process(
        const NodeGraph& graph,
        const GraphExecutionPlan& plan,
        size_t frameCount,
        AudioProcessTiming timing) const {
    return process(graph, plan, frameCount, timing, {});
}

GraphAudioResult GraphAudioExecutor::process(
        const NodeGraph& graph,
        const GraphExecutionPlan& plan,
        size_t frameCount,
        AudioProcessTiming timing,
        AudioVoiceContext voice,
        size_t traversalColumnCount) const {
    return processInternal(
            plan,
            frameCount,
            timing,
            std::move(voice),
            CompleteDiagnosticExecution { traversalColumnCount });
}

GraphAudioResult GraphAudioExecutor::processProbe(
        const GraphExecutionPlan& plan,
        const CompiledSignalProbe& probe,
        size_t frameCount,
        AudioProcessTiming timing,
        const AudioVoiceContext& voice,
        size_t traversalColumnCount,
        double previewNoteOffTime) const {
    if (probe.sourceStepIndex < 0
            || (size_t) probe.sourceStepIndex >= plan.steps.size()) {
        return {};
    }
    const auto activeSteps = probeExecutionSteps(plan, probe.sourceStepIndex);
    return processInternal(
            plan,
            frameCount,
            timing,
            voice,
            CompleteDiagnosticExecution {
                    traversalColumnCount,
                    &activeSteps,
                    probe.sourceStepIndex,
                    nullptr,
                    false,
                    previewNoteOffTime
            });
}

GraphAudioResult GraphAudioExecutor::processProbes(
        const GraphExecutionPlan& plan,
        const std::vector<CompiledSignalProbe>& probes,
        size_t frameCount,
        AudioProcessTiming timing,
        const AudioVoiceContext& voice,
        size_t traversalColumnCount,
        double previewNoteOffTime) const {
    std::vector<int> sources;
    sources.reserve(probes.size());
    for (const auto& probe : probes) {
        if (probe.sourceStepIndex >= 0
                && (size_t) probe.sourceStepIndex < plan.steps.size()) {
            sources.push_back(probe.sourceStepIndex);
        }
    }
    if (sources.empty()) {
        return {};
    }

    const auto activeSteps = probeExecutionSteps(plan, sources);
    std::vector<uint8_t> capturedSteps(plan.steps.size());
    for (const int source : sources) {
        capturedSteps[(size_t) source] = 1;
    }
    return processInternal(plan, frameCount, timing, voice,
            CompleteDiagnosticExecution {
                    traversalColumnCount,
                    &activeSteps,
                    -1,
                    &capturedSteps,
                    false,
                    previewNoteOffTime
            });
}

GraphAudioResultView GraphAudioExecutor::processIncremental(
        const NodeGraph& graph,
        const GraphExecutionPlan& plan,
        size_t frameCount,
        const std::vector<String>& dirtyNodeIds,
        CancellationCheck cancellationCheck) const {
    const std::unordered_set<String> dirtyIds(dirtyNodeIds.begin(), dirtyNodeIds.end());
    std::vector<uint8_t> dirtyNodes(plan.steps.size());
    for (size_t stepIndex = 0; stepIndex < plan.steps.size(); ++stepIndex) {
        dirtyNodes[stepIndex] = dirtyIds.count(plan.steps[stepIndex].nodeId) != 0;
    }
    return processIncrementalIndexed(
            graph,
            plan,
            frameCount,
            dirtyNodes,
            std::move(cancellationCheck));
}

GraphAudioResultView GraphAudioExecutor::processIncrementalIndexed(
        const NodeGraph& graph,
        const GraphExecutionPlan& plan,
        size_t frameCount,
        const std::vector<uint8_t>& dirtyNodes,
        CancellationCheck cancellationCheck) const {
    AudioVoiceContext voice;
    voice.events.push_back({ NoteLifecycleType::NoteOn, 0, voice.voiceIndex });
    return processIncrementalIndexed(
            graph,
            plan,
            frameCount,
            dirtyNodes,
            std::move(voice),
            std::move(cancellationCheck));
}

GraphAudioResultView GraphAudioExecutor::processIncrementalIndexed(
        const NodeGraph& graph,
        const GraphExecutionPlan& plan,
        size_t frameCount,
        const std::vector<uint8_t>& dirtyNodes,
        AudioVoiceContext voice,
        CancellationCheck cancellationCheck,
        size_t traversalColumnCount) const {
    GraphAudioResultView result;
    processInternal(
            plan,
            frameCount,
            {},
            voice,
            IncrementalDiagnosticExecution {
                    dirtyNodes,
                    cancellationCheck,
                    result,
                    traversalColumnCount
            });
    return result;
}

void GraphAudioExecutor::clearIncrementalCache() const {
    diagnosticNodeIds.clear();
    diagnosticCache.clear();
    diagnosticProcessCounts.clear();
}

void GraphAudioExecutor::resetExecutionState() const {
    envelopeTimingExecutor.reset();
    cachedPreviewReleaseDuration = 0.;
    cachedPreviewNoteOffTime = 1.;
    clearIncrementalCache();
    processorCache.clear();
    preparedVoices.clear();
    spectralTransforms.reset();
    bufferSlots.clear();
    voiceMixSlots.clear();
    realtimeOutput = nullptr;
}

size_t GraphAudioExecutor::diagnosticProcessCount(const String& nodeId) const {
    for (size_t index = 0; index < diagnosticNodeIds.size(); ++index) {
        if (diagnosticNodeIds[index] == nodeId && index < diagnosticProcessCounts.size()) {
            return diagnosticProcessCounts[index];
        }
    }
    return 0;
}

GraphAudioOutputView GraphAudioExecutor::processRealtime(
        const GraphExecutionPlan& plan,
        size_t frameCount,
        AudioProcessTiming timing,
        const AudioVoiceContext& voice,
        GraphProcessObserver* observer,
        GraphExecutionOperationCounts* operationCounts) const {
    processInternal(
            plan,
            frameCount,
            timing,
            voice,
            RealtimeExecution {
                    ProcessingPass::Complete,
                    observer,
                    operationCounts
            });
    return { realtimeOutput };
}

void GraphAudioExecutor::beginRealtimeVoiceMix(
        const GraphExecutionPlan& plan,
        size_t frameCount) const {
    jassert(frameCount <= voiceMixArena.frameCapacity);
    const auto initializeMixBuffer = [&](int bufferIndex) {
        if (bufferIndex < 0 || (size_t) bufferIndex >= voiceMixSlots.size()) {
            return;
        }
        const auto& buffer = plan.buffers[(size_t) bufferIndex];
        auto& payload = voiceMixSlots[(size_t) bufferIndex];
        payload.domain = buffer.domain;
        payload.channelLayout = buffer.channelLayout;
        payload.block.samples.resize(frameCount);
        Buffer<float>(payload.block.samples.data(), (int) frameCount).zero();
        payload.secondaryBlock.samples.resize(frameCount);
        Buffer<float>(
                payload.secondaryBlock.samples.data(),
                (int) frameCount).zero();
    };
    if (plan.globalInputBufferIndex >= 0) {
        initializeMixBuffer(plan.globalInputBufferIndex);
        return;
    }
    for (const int bufferIndex : plan.voiceMixBufferIndices) {
        initializeMixBuffer(bufferIndex);
    }
}

void GraphAudioExecutor::processRealtimeVoiceToMix(
        const GraphExecutionPlan& plan,
        size_t frameCount,
        AudioProcessTiming timing,
        const AudioVoiceContext& voice,
        GraphExecutionOperationCounts* operationCounts) const {
    processInternal(
            plan,
            frameCount,
            timing,
            voice,
            RealtimeExecution {
                    ProcessingPass::Voice,
                    nullptr,
                    operationCounts
            });
    mixVoiceBoundary(plan, frameCount);
}

GraphAudioOutputView GraphAudioExecutor::processRealtimeGlobal(
        const GraphExecutionPlan& plan,
        size_t frameCount,
        AudioProcessTiming timing,
        GraphExecutionOperationCounts* operationCounts) const {
    loadMixedVoiceBoundary(plan, frameCount);
    AudioVoiceContext context;
    context.voiceIndex = globalProcessorIndex;
    processInternal(
            plan,
            frameCount,
            timing,
            context,
            RealtimeExecution {
                    ProcessingPass::Global,
                    nullptr,
                    operationCounts
            });
    return { realtimeOutput };
}

const SignalPayload* GraphAudioExecutor::outputMonitorSignal(const GraphExecutionPlan& plan) const {
    if (!plan.defaultOutputProbe.has_value()) {
        return nullptr;
    }
    const auto& tap = *plan.defaultOutputProbe;
    if (tap.sourceStepIndex < 0 || (size_t) tap.sourceStepIndex >= plan.steps.size()) {
        return nullptr;
    }
    const auto& outputs = plan.steps[(size_t) tap.sourceStepIndex].outputs;
    if (tap.sourceOutputIndex < 0 || (size_t) tap.sourceOutputIndex >= outputs.size()) {
        return nullptr;
    }
    const int buffer = outputs[(size_t) tap.sourceOutputIndex].bufferIndex;
    return buffer >= 0 && (size_t) buffer < bufferSlots.size() ? &bufferSlots[(size_t) buffer] : nullptr;
}

GraphAudioResult GraphAudioExecutor::processInternal(
        const GraphExecutionPlan& plan,
        size_t frameCount,
        AudioProcessTiming timing,
        const AudioVoiceContext& voice,
        const ProcessingMode& mode) const {
    const auto* completeDiagnostics = std::get_if<CompleteDiagnosticExecution>(&mode);
    const auto* activeSteps = completeDiagnostics != nullptr
            ? completeDiagnostics->activeSteps
            : nullptr;
    const auto* incrementalDiagnostics = std::get_if<IncrementalDiagnosticExecution>(&mode);
    const auto* realtime = std::get_if<RealtimeExecution>(&mode);
    const bool captureDiagnostics = realtime == nullptr;
    const auto* dirtyNodes = incrementalDiagnostics != nullptr
            ? &incrementalDiagnostics->dirtyNodes
            : nullptr;
    const CancellationCheck* cancellationCheck = incrementalDiagnostics != nullptr
            ? &incrementalDiagnostics->cancellationCheck
            : nullptr;
    GraphAudioResultView* incrementalResult = incrementalDiagnostics != nullptr
            ? &incrementalDiagnostics->result
            : nullptr;
    const ProcessingPass pass = realtime != nullptr
            ? realtime->pass
            : ProcessingPass::Complete;
    GraphProcessObserver* observer = realtime != nullptr ? realtime->observer : nullptr;
    GraphExecutionOperationCounts* operationCounts = realtime != nullptr
            ? realtime->operationCounts
            : nullptr;
    if (captureDiagnostics) {
        AudioExecutionSpec executionSpec;
        executionSpec.maximumFrameCount = frameCount;
        executionSpec.sampleRate = timing.sampleRate;
        executionSpec.bpm = timing.bpm;
        executionSpec.beatsPerMeasure = timing.beatsPerMeasure;
        executionSpec.traversalColumnCount = completeDiagnostics != nullptr
                ? completeDiagnostics->traversalColumnCount
                : incrementalDiagnostics != nullptr
                        ? incrementalDiagnostics->traversalColumnCount
                        : 0;
        executionSpec.prewarmTraversalGrid = false;
        prepareExecutionInternal(
                plan,
                executionSpec,
                voice.voiceIndex,
                ProcessingPass::Complete,
                activeSteps);
    }

    const auto preparedVoice = preparedVoices.find(voice.voiceIndex);
    if (frameCount > workArena.frameCapacity
            || bufferSlots.size() != plan.buffers.size()
            || preparedVoice == preparedVoices.end()
            || preparedVoice->second.plan != &plan
            || preparedVoice->second.processors.size() != plan.steps.size()
            || preparedVoice->second.steps.size() != plan.steps.size()) {
        jassertfalse;
        return {};
    }

    const bool timingOnly = completeDiagnostics != nullptr && completeDiagnostics->envelopeTimingOnly;
    const double releaseDuration = captureDiagnostics && !timingOnly
            ? measurePreviewRelease(plan, voice, timing) : 0.;
    const double noteOffTime = completeDiagnostics != nullptr
            ? jlimit(0., 1., completeDiagnostics->noteOffTime) : 1.;
    const bool timelineChanged = releaseDuration != cachedPreviewReleaseDuration
            || noteOffTime != cachedPreviewNoteOffTime;
    GraphAudioResult result;
    result.previewReleaseDuration = releaseDuration;
    if (incrementalResult != nullptr) {
        incrementalResult->previewReleaseDuration = releaseDuration;
    }
    bool cacheMatchesPlan = !captureDiagnostics
            || diagnosticNodeIds.size() == plan.steps.size();
    if (captureDiagnostics && cacheMatchesPlan) {
        for (size_t stepIndex = 0; stepIndex < plan.steps.size(); ++stepIndex) {
            if (diagnosticNodeIds[stepIndex] != plan.steps[stepIndex].nodeId) {
                cacheMatchesPlan = false;
                break;
            }
        }
    }
    if (captureDiagnostics && !cacheMatchesPlan) {
        diagnosticNodeIds.clear();
        diagnosticNodeIds.reserve(plan.steps.size());
        for (const auto& step : plan.steps) {
            diagnosticNodeIds.push_back(step.nodeId);
        }
        diagnosticCache.assign(plan.steps.size(), std::nullopt);
        diagnosticProcessCounts.assign(plan.steps.size(), 0);
    } else if (captureDiagnostics && diagnosticProcessCounts.size() != plan.steps.size()) {
        diagnosticProcessCounts.resize(plan.steps.size());
    }
    std::vector<std::optional<NodeAudioResult>> stagedDiagnosticResults;
    if (incrementalResult != nullptr) {
        stagedDiagnosticResults.resize(plan.steps.size());
    }
    realtimeOutput = nullptr;

    if (pass != ProcessingPass::Global) {
        if (operationCounts != nullptr) {
            operationCounts->modulationBindingVisits += (uint32_t)
                    preparedVoice->second.modulationBindings.size();
        }
        for (const auto& binding : preparedVoice->second.modulationBindings) {
            SignalPayload& payload = bufferSlots[binding.bufferIndex];
            payload.domain = PortDomain::ControlSignal;
            payload.channelLayout = ChannelLayout::Mono;
            payload.block.samples.resize(frameCount);
            ModulationSource::renderAudioBlock(
                    *binding.source,
                    voice,
                    { payload.block.samples.data(), (int) frameCount },
                    binding.noteOffset);
        }
    }

    if (operationCounts != nullptr) {
        operationCounts->stepVisits += (uint32_t) preparedVoice->second.stepIndices.size();
    }
    for (const size_t stepIndex : preparedVoice->second.stepIndices) {
        if (activeSteps != nullptr && (*activeSteps)[stepIndex] == 0) {
            continue;
        }
        if (captureDiagnostics) {
            ++result.processedStepCount;
        }
        if (dirtyNodes != nullptr
                && cancellationCheck != nullptr
                && *cancellationCheck
                && !(*cancellationCheck)()) {
            if (incrementalResult != nullptr) {
                incrementalResult->cancelled = true;
            }
            return result;
        }
        const auto& step = plan.steps[stepIndex];
        const bool captureNodeResult = !timingOnly && (completeDiagnostics == nullptr
                || (completeDiagnostics->capturedSteps != nullptr
                        ? (*completeDiagnostics->capturedSteps)[stepIndex] != 0
                        : completeDiagnostics->capturedStepIndex < 0
                                || completeDiagnostics->capturedStepIndex == (int) stepIndex));
        if (pass == ProcessingPass::Complete && step.kind == NodeKind::GlobalInput) {
            loadCompleteVoiceBoundary(plan, frameCount);
        }
        auto* oscillatorRegion = oscillatorRegionForStep(
                preparedVoice->second,
                stepIndex);
        if (oscillatorRegion != nullptr
                && !captureDiagnostics
                && observer == nullptr
                && stepIndex != (size_t) oscillatorRegion->materializationStepIndex) {
            continue;
        }
        const bool hasCachedResult = captureDiagnostics
                && diagnosticCache[stepIndex].has_value()
                && diagnosticCache[stepIndex]->previewReleaseDuration == releaseDuration
                && diagnosticCache[stepIndex]->previewNoteOffTime == noteOffTime;
        const bool explicitlyDirty = timelineChanged || dirtyNodes == nullptr || (*dirtyNodes)[stepIndex] != 0;
        if (captureDiagnostics && hasCachedResult && !explicitlyDirty) {
            const auto& cachedOutputs = diagnosticCache[stepIndex]->outputs;
            for (size_t outputIndex = 0; outputIndex < step.outputs.size(); ++outputIndex) {
                const int bufferIndex = step.outputs[outputIndex].bufferIndex;
                if (bufferIndex < 0 || outputIndex >= cachedOutputs.size()) {
                    continue;
                }
                bufferSlots[(size_t) bufferIndex] = cachedOutputs[outputIndex].second;
            }
            continue;
        }
        NodeAudioProcessor* processor = stepIndex < preparedVoice->second.processors.size()
                ? preparedVoice->second.processors[stepIndex]
                : nullptr;

        if (processor == nullptr) {
            continue;
        }

        auto& preparedStep = preparedVoice->second.steps[stepIndex];
        AudioProcessContext& context = preparedStep.context;
        context.frameCount = frameCount;
        context.traversalColumnCount = preparedVoice->second.traversalColumnCount;
        context.timing = timing;
        context.voiceView = &voice;
        context.captureTraversalGrid = captureDiagnostics && !timingOnly;
        context.previewReleaseDuration = releaseDuration;
        context.previewNoteOffTime = noteOffTime;
        context.outputs.clear();
        if (operationCounts != nullptr) {
            ++operationCounts->contextPatches;
            operationCounts->spectralTransferBindingVisits
                    += preparedStep.spectralTransferBindingCount;
        }

        const bool outputNode = step.outputSink;
        if (!captureDiagnostics && observer == nullptr
                && !preparedStep.hasBufferOutput && !outputNode) {
            continue;
        }
        if (!captureDiagnostics && outputNode) {
            realtimeOutput = inputAt(context, 0);
            if (observer != nullptr) {
                observer->nodeProcessed(step.nodeId, context);
            }
            continue;
        }

        auto* nodes = operationCounts == nullptr ? nullptr : operationCounts->nodes;
        const auto started = nodes == nullptr ? std::chrono::steady_clock::time_point {}
                                              : std::chrono::steady_clock::now();
        const bool oscillatorMaterializer = oscillatorRegion != nullptr
                && stepIndex == (size_t) oscillatorRegion->materializationStepIndex;
        if (oscillatorMaterializer) {
            SignalPayload output;
            if (captureDiagnostics) {
                processor->process(context);
                if (!context.outputs.empty()) {
                    output = std::move(context.outputs.front());
                }
            } else {
                output = makeOutputPayload(context, 0);
            }
            output.domain = PortDomain::TimeSignal;
            output.channelLayout = ChannelLayout::StereoPair;
            output.block.samples.resize(frameCount);
            output.secondaryBlock.samples.resize(frameCount);
            renderOscillatorRegion(
                    *oscillatorRegion,
                    voice,
                    timing,
                    bufferSlots.data(),
                    bufferSlots.size(),
                    frameCount,
                    output,
                    operationCounts == nullptr
                            ? nullptr
                            : &operationCounts->oscillator);
            if (context.captureTraversalGrid) {
                const int oscillatorNoteNumber = voice.oscillatorNoteNumber >= 0
                        ? voice.oscillatorNoteNumber
                        : voice.controls.noteNumber;
                const int midiNote = oscillatorNoteNumber
                        + oscillatorRegion->midiNoteOffset;
                oscillatorRegion->processor->renderTraversal(
                        output.traversalGrid,
                        midiNote);
                oscillatorRegion->processor->renderTraversal(
                        output.secondaryTraversalGrid,
                        midiNote);
            }
            publishSingleOutput(context, std::move(output));
        } else {
            processor->process(context);
        }
        if (nodes != nullptr) {
            nodes->finish(stepIndex, context.nodeKey, step.kind, started);
        }
        if (captureDiagnostics) {
            ++diagnosticProcessCounts[stepIndex];
        }

        if (observer != nullptr) {
            observer->nodeProcessed(step.nodeId, context);
        }

        SignalPayload* outputInput = outputNode ? inputAt(context, 0) : nullptr;

        std::vector<std::pair<String, SignalPayload>> nodeOutputs;
        for (size_t i = 0; i < context.outputs.size(); ++i) {
            const String portId = i < context.outputPorts.size()
                    ? context.outputPorts[i].portId
                    : "out";

            if (i < step.outputs.size() && step.outputs[i].bufferIndex >= 0) {
                bufferSlots[(size_t) step.outputs[i].bufferIndex] = std::move(context.outputs[i]);
                if (captureDiagnostics && captureNodeResult) {
                    nodeOutputs.push_back({ portId, bufferSlots[(size_t) step.outputs[i].bufferIndex] });
                }
            } else if (captureDiagnostics && captureNodeResult) {
                nodeOutputs.push_back({ portId, std::move(context.outputs[i]) });
            }
        }

        if (captureDiagnostics && captureNodeResult
                && step.kind == NodeKind::GlobalInput
                && nodeOutputs.empty()) {
            for (const auto& output : step.outputs) {
                if (output.bufferIndex < 0
                        || (size_t) output.bufferIndex >= bufferSlots.size()) {
                    continue;
                }
                nodeOutputs.push_back({
                        output.portId,
                        bufferSlots[(size_t) output.bufferIndex]
                });
            }
        }

        if (!captureDiagnostics) {
            if (outputNode) {
                realtimeOutput = outputInput;
            }
            continue;
        }
        if (!captureNodeResult) {
            continue;
        }

        if (captureDiagnostics && nodeOutputs.empty()) {
            SignalPayload silent;
            silent.block.samples.resize(frameCount);
            if (!context.outputPorts.empty()) {
                silent.domain = context.outputPorts.front().domain;
                silent.channelLayout = context.outputPorts.front().channelLayout;
            }

            nodeOutputs.push_back({ "out", std::move(silent) });
        }

        std::vector<SignalTraversalGrid> probeTraversalGrids;
        probeTraversalGrids.reserve(nodeOutputs.size());
        for (size_t outputIndex = 0; outputIndex < nodeOutputs.size(); ++outputIndex) {
            const SignalTraversalGrid* observation = processor->probeTraversalGrid(
                    context,
                    outputIndex);
            probeTraversalGrids.push_back(
                    observation != nullptr && observation->isValid()
                            ? *observation
                            : nodeOutputs[outputIndex].second.traversalGrid);
        }

        NodeAudioResult nodeResult {
                step.nodeId,
                nodeOutputs.front().second,
                std::move(nodeOutputs),
                std::move(probeTraversalGrids)
        };
        nodeResult.previewReleaseDuration = releaseDuration;
        nodeResult.previewNoteOffTime = noteOffTime;
        if (incrementalResult != nullptr) {
            stagedDiagnosticResults[stepIndex] = std::move(nodeResult);
        } else {
            result.nodes.push_back(std::move(nodeResult));
            diagnosticCache[stepIndex] = result.nodes.back();
            if (outputNode) {
                result.output = result.nodes.back().output;
            }
        }
    }

    if (captureDiagnostics && dirtyNodes != nullptr) {
        for (size_t stepIndex = 0; stepIndex < stagedDiagnosticResults.size(); ++stepIndex) {
            if (stagedDiagnosticResults[stepIndex].has_value()) {
                diagnosticCache[stepIndex] = std::move(stagedDiagnosticResults[stepIndex]);
            }
        }
        for (size_t stepIndex = 0; stepIndex < plan.steps.size(); ++stepIndex) {
            if (!diagnosticCache[stepIndex].has_value()) {
                continue;
            }
            incrementalResult->nodes.push_back(&*diagnosticCache[stepIndex]);
            if (plan.steps[stepIndex].outputSink) {
                incrementalResult->output = &diagnosticCache[stepIndex]->output;
            }
        }
    }

    if (captureDiagnostics && !timingOnly) {
        cachedPreviewReleaseDuration = releaseDuration;
        cachedPreviewNoteOffTime = noteOffTime;
    }
    return result;
}

void GraphAudioExecutor::prepareExecution(
        const GraphExecutionPlan& plan,
        const AudioExecutionSpec& spec,
        int voiceIndex) const {
    prepareExecutionInternal(
            plan,
            spec,
            voiceIndex,
            ProcessingPass::Complete);
}

void GraphAudioExecutor::prepareRealtimeVoiceExecution(
        const GraphExecutionPlan& plan,
        const AudioExecutionSpec& spec,
        int voiceIndex) const {
    prepareExecutionInternal(plan, spec, voiceIndex, ProcessingPass::Voice);
}

void GraphAudioExecutor::prepareRealtimeGlobalExecution(
        const GraphExecutionPlan& plan,
        const AudioExecutionSpec& spec) const {
    prepareExecutionInternal(
            plan,
            spec,
            globalProcessorIndex,
            ProcessingPass::Global);
}

void GraphAudioExecutor::prepareExecutionInternal(
        const GraphExecutionPlan& plan,
        const AudioExecutionSpec& spec,
        int voiceIndex,
        ProcessingPass pass,
        const std::vector<uint8_t>* activeSteps) const {
    NodeAudioProcessorFactory factory;
    const size_t traversalColumnCapacity = spec.traversalColumnCount > 0
            ? std::max(spec.traversalColumnCount, plan.maximumTraversalColumns)
            : std::max(spec.maximumFrameCount, plan.maximumTraversalColumns);
    const size_t gridValueCapacity = pass == ProcessingPass::Complete
            ? spec.maximumFrameCount * traversalColumnCapacity
            : 0;
    const bool workspaceMatches = workArena.frameCapacity == spec.maximumFrameCount
            && workArena.inputCapacity == plan.maximumInputCount
            && workArena.outputCapacity == plan.maximumOutputCount
            && workArena.gridValueCapacity == gridValueCapacity
            && bufferSlots.size() == plan.buffers.size();
    if (!workspaceMatches) {
        workArena.prepare(
                spec.maximumFrameCount,
                plan.maximumInputCount,
                plan.maximumOutputCount,
                gridValueCapacity);
        bufferSlots.clear();
        if (!workArena.preparePayloadStorage(plan.buffers.size())) {
            workArena.frameCapacity = 0;
            jassertfalse;
            return;
        }
        bufferSlots.resize(plan.buffers.size());
        for (auto& slot : bufferSlots) {
            workArena.bind(slot);
        }
    }
    if (pass != ProcessingPass::Complete) {
        const bool mixWorkspaceMatches = voiceMixArena.frameCapacity == spec.maximumFrameCount
                && voiceMixSlots.size() == plan.buffers.size();
        if (!mixWorkspaceMatches) {
            voiceMixArena.prepare(spec.maximumFrameCount, 0, 0, 0);
            voiceMixSlots.clear();
            if (!voiceMixArena.preparePayloadStorage(plan.buffers.size())) {
                voiceMixArena.frameCapacity = 0;
                jassertfalse;
                return;
            }
            voiceMixSlots.resize(plan.buffers.size());
            for (auto& slot : voiceMixSlots) {
                voiceMixArena.bind(slot);
            }
        }
    }
    PreparedVoice& preparedVoice = preparedVoices[voiceIndex];
    const bool globalPreparation = pass == ProcessingPass::Global;
    const bool rebuildOscillatorRegions = !globalPreparation
            && !oscillatorPreparationMatches(plan, preparedVoice, spec, activeSteps);
    preparedVoice.voiceIndex = voiceIndex;
    preparedVoice.plan = &plan;
    preparedVoice.maximumFrameCount = spec.maximumFrameCount;
    preparedVoice.traversalColumnCount = spec.traversalColumnCount;
    preparedVoice.sampleRate = spec.sampleRate;
    preparedVoice.processors.clear();
    preparedVoice.processors.reserve(plan.steps.size());
    preparedVoice.stepIndices.clear();
    preparedVoice.stepIndices.reserve(plan.steps.size());
    preparedVoice.tailProcessors.clear();
    preparedVoice.modulationBindings.clear();
    preparedVoice.steps.clear();
    preparedVoice.steps.resize(plan.steps.size());
    if (pass != ProcessingPass::Global) {
        preparedVoice.modulationBindings.reserve(plan.buffers.size());
        for (size_t bufferIndex = 0; bufferIndex < plan.buffers.size(); ++bufferIndex) {
            const auto& buffer = plan.buffers[bufferIndex];
            if (buffer.defaultModulationSlot == DefaultModulationSlot::None) {
                continue;
            }
            const auto configuration = std::dynamic_pointer_cast<
                    const ModulationTripleConfiguration>(buffer.defaultModulation);
            if (configuration == nullptr) {
                continue;
            }
            const int sourceIndex = (int) buffer.defaultModulationSlot - 1;
            preparedVoice.modulationBindings.push_back({
                    bufferIndex,
                    &configuration->source((size_t) sourceIndex, buffer.envelopeModulationProfile),
                    buffer.defaultModulationNoteOffset
            });
        }
    }

    for (size_t stepIndex = 0; stepIndex < plan.steps.size(); ++stepIndex) {
        const auto& step = plan.steps[stepIndex];
        const bool globalStep = step.ownershipScope == RuntimeOwnershipScope::Global;
        if ((activeSteps != nullptr && (*activeSteps)[stepIndex] == 0)
                || (pass == ProcessingPass::Voice && globalStep)
                || (pass == ProcessingPass::Global && !globalStep)) {
            preparedVoice.processors.push_back(nullptr);
            continue;
        }
        preparedVoice.stepIndices.push_back(stepIndex);
        auto& preparedStep = preparedVoice.steps[stepIndex];
        prepareStepContext(plan, step, preparedStep);
        AudioExecutionSpec stepSpec = spec;
        if (!step.outputs.empty()) {
            stepSpec.domain = step.outputs.front().domain;
            stepSpec.channelLayout = step.outputs.front().channelLayout;
        }
        NodeAudioProcessor* processor = processorCache.preparedProcessorFor(
                step.nodeId,
                voiceIndex,
                step.audioRole,
                factory,
                step.configuration,
                stepSpec);
        preparedVoice.processors.push_back(processor);
        if (step.ownsVoiceTail && processor != nullptr) {
            preparedVoice.tailProcessors.push_back(processor);
        }
    }

    if (globalPreparation) {
        preparedVoice.oscillatorRegions.clear();
        preparedVoice.oscillatorRegionByStep.assign(plan.steps.size(), nullptr);
    } else if (rebuildOscillatorRegions || std::any_of(
            preparedVoice.oscillatorRegions.begin(), preparedVoice.oscillatorRegions.end(),
            [](const auto& region) { return region->processor->envelopeLayoutChanged(); })) {
        preparedVoice.oscillatorRegions.clear();
        preparedVoice.oscillatorRegionByStep.assign(plan.steps.size(), nullptr);
        for (int regionIndex = 0; regionIndex < (int) plan.oscillatorRegions.size(); ++regionIndex) {
            const auto& region = plan.oscillatorRegions[(size_t) regionIndex];
            if (activeSteps != nullptr
                    && (region.materializationStepIndex < 0
                    || (*activeSteps)[(size_t) region.materializationStepIndex] == 0)) {
                continue;
            }
            const auto* compiledContext = voiceContextForRegion(plan, region);
            if (compiledContext == nullptr) {
                continue;
            }
            const int maximumCycleSamples = maximumCycleSamplesFor(
                    spec.sampleRate,
                    *compiledContext);
            if (!spectralTransforms) {
                spectralTransforms = std::make_unique<SpectralFrameTransformStage>();
            }
            auto processor = prepareOscillatorRegion(
                    *spectralTransforms,
                    plan,
                    region,
                    *compiledContext,
                    spec,
                    maximumCycleSamples,
                    preparedVoice.processors);
            if (processor == nullptr) {
                continue;
            }
            auto preparedRegion = std::make_unique<PreparedVoice::OscillatorRegion>();
            preparedRegion->planRegionIndex = regionIndex;
            preparedRegion->materializationStepIndex = region.materializationStepIndex;
            preparedRegion->midiNoteOffset = compiledContext->octave * 12;
            preparedRegion->configurationRevisions.reserve(region.stepIndices.size());
            for (const int operationIndex : region.stepIndices) {
                preparedRegion->configurationRevisions.push_back(
                        plan.steps[(size_t) operationIndex].configuration.revision);
            }
            if (compiledContext->pitchEnvelopeNodeId.isEmpty()) {
                preparedRegion->pitchEnvelopeUnitValues
                        = compiledContext->pitchEnvelopeUnitValues;
            }
            preparedRegion->processor = std::move(processor);
            for (const int stepIndex : region.stepIndices) {
                preparedVoice.oscillatorRegionByStep[(size_t) stepIndex]
                        = preparedRegion.get();
            }
            preparedVoice.oscillatorRegions.push_back(std::move(preparedRegion));
        }
    }
    removeUnreferencedProcessors();
}

void GraphAudioExecutor::prepareStepContext(
        const GraphExecutionPlan& plan,
        const GraphExecutionStep& step,
        PreparedVoice::Step& preparedStep) const {
    AudioProcessContext& context = preparedStep.context;
    context.nodeKey = (uint64_t) step.nodeId.hashCode64();
    context.liveEnvelopeMorph = step.liveEnvelopeMorph;
    context.traversalDurationSeconds = 0.0;
    if (step.oscillatorRegionIndex >= 0
            && (size_t) step.oscillatorRegionIndex < plan.oscillatorRegions.size()) {
        const auto* voiceContext = voiceContextForRegion(
                plan,
                plan.oscillatorRegions[(size_t) step.oscillatorRegionIndex]);
        if (voiceContext != nullptr) {
            context.traversalDurationSeconds = voiceContext->voiceDurationSeconds;
        }
    }
    context.workArena = &workArena;
    context.configuration = &step.configuration;
    context.parameterView = nullptr;
    context.parameters.clear();
    context.inputs.clear();
    context.inputViews.prepare(plan.maximumInputCount);
    context.inputViews.assign(plan.maximumInputCount, nullptr);
    context.magnitudeTransfers.prepare(plan.maximumInputCount);
    context.magnitudeTransfers.assign(
            plan.maximumInputCount,
            SpectralMagnitudeTransfer {});
    context.attachments.prepare(plan.maximumAttachmentCount);
    context.outputPorts.prepare(plan.maximumOutputCount);
    context.outputViews.prepare(plan.maximumOutputCount);
    context.outputViews.assign(step.outputs.size(), nullptr);
    context.outputs.prepare(plan.maximumOutputCount);

    for (size_t outputIndex = 0; outputIndex < step.outputs.size(); ++outputIndex) {
        const auto& output = step.outputs[outputIndex];
        context.outputPorts.push_back({
                output.portId,
                output.domain,
                output.channelLayout
        });
        if (output.bufferIndex >= 0) {
            context.outputViews[outputIndex]
                    = &bufferSlots[(size_t) output.bufferIndex];
            preparedStep.hasBufferOutput = true;
        }
    }
    for (const auto& input : step.inputs) {
        if (input.destPortIndex < 0) {
            continue;
        }
        const size_t inputIndex = (size_t) input.destPortIndex;
        const int sourceBufferIndex = input.magnitudeTransfer.isActive()
                ? input.magnitudeTransfer.sourceBufferIndex
                : input.sourceBufferIndex;
        if (sourceBufferIndex >= 0
                && (size_t) sourceBufferIndex < bufferSlots.size()) {
            context.inputViews[inputIndex] = &bufferSlots[(size_t) sourceBufferIndex];
        }
        if (input.magnitudeTransfer.isActive()) {
            context.magnitudeTransfers[inputIndex] = resolveSpectralMagnitudeTransfer(
                    plan,
                    input.magnitudeTransfer);
            ++preparedStep.spectralTransferBindingCount;
        }
    }
    for (const auto& attachment : step.attachments) {
        if (attachment.sourceBufferIndex < 0
                || (size_t) attachment.sourceBufferIndex >= bufferSlots.size()) {
            continue;
        }
        context.attachments.push_back({
                attachment.sourceNodeId,
                attachment.sourcePortId,
                attachment.destPortId,
                attachment.domain,
                &bufferSlots[(size_t) attachment.sourceBufferIndex]
        });
    }
}

void GraphAudioExecutor::mixVoiceBoundary(
        const GraphExecutionPlan& plan,
        size_t frameCount) const {
    for (const int sourceBufferIndex : plan.voiceMixBufferIndices) {
        const int mixBufferIndex = plan.globalInputBufferIndex;
        if (sourceBufferIndex < 0
                || mixBufferIndex < 0
                || (size_t) sourceBufferIndex >= bufferSlots.size()
                || (size_t) mixBufferIndex >= voiceMixSlots.size()) {
            continue;
        }
        const auto& source = bufferSlots[(size_t) sourceBufferIndex];
        auto& mixed = voiceMixSlots[(size_t) mixBufferIndex];
        mixed.domain = source.domain;
        mixed.channelLayout = source.channelLayout;
        mixed.block.samples.resize(frameCount);
        Buffer<float>(mixed.block.samples.data(), (int) frameCount).add(
                Buffer<float>(
                        const_cast<float*>(source.block.samples.data()),
                        (int) frameCount));
        if (source.isStereo()) {
            mixed.secondaryBlock.samples.resize(frameCount);
            Buffer<float>(mixed.secondaryBlock.samples.data(), (int) frameCount).add(
                    Buffer<float>(
                            const_cast<float*>(source.secondaryBlock.samples.data()),
                            (int) frameCount));
        }
    }
}

void GraphAudioExecutor::loadCompleteVoiceBoundary(
        const GraphExecutionPlan& plan,
        size_t frameCount) const {
    const int destinationIndex = plan.globalInputBufferIndex;
    if (destinationIndex < 0 || (size_t) destinationIndex >= bufferSlots.size()) {
        return;
    }

    auto& destination = bufferSlots[(size_t) destinationIndex];
    destination.domain = PortDomain::TimeSignal;
    destination.channelLayout = ChannelLayout::LinkedStereo;
    destination.block.samples.resize(frameCount);
    destination.secondaryBlock.samples.resize(frameCount);
    Buffer<float> left(destination.block.samples.data(), (int) frameCount);
    Buffer<float> right(destination.secondaryBlock.samples.data(), (int) frameCount);
    left.zero();
    right.zero();
    destination.traversalGrid.values.clear();
    destination.traversalGrid.metadata = {};
    destination.traversalGrid.columns = 0;
    destination.traversalGrid.rows = 0;
    destination.secondaryTraversalGrid.values.clear();
    destination.secondaryTraversalGrid.metadata = {};
    destination.secondaryTraversalGrid.columns = 0;
    destination.secondaryTraversalGrid.rows = 0;

    for (const int sourceIndex : plan.voiceMixBufferIndices) {
        if (sourceIndex < 0 || (size_t) sourceIndex >= bufferSlots.size()) {
            continue;
        }
        const auto& source = bufferSlots[(size_t) sourceIndex];
        if (source.block.samples.size() < frameCount) {
            continue;
        }
        left.add(Buffer<float>(
                const_cast<float*>(source.block.samples.data()),
                (int) frameCount));
        if (source.isStereo() && source.secondaryBlock.samples.size() >= frameCount) {
            right.add(Buffer<float>(
                    const_cast<float*>(source.secondaryBlock.samples.data()),
                    (int) frameCount));
        } else {
            right.add(Buffer<float>(
                    const_cast<float*>(source.block.samples.data()),
                    (int) frameCount));
        }
        if (!destination.traversalGrid.isValid()
                && source.traversalGrid.isValid()) {
            destination.traversalGrid = source.traversalGrid;
        }
        if (!destination.secondaryTraversalGrid.isValid()
                && source.secondaryTraversalGrid.isValid()) {
            destination.secondaryTraversalGrid = source.secondaryTraversalGrid;
        }
    }
}

void GraphAudioExecutor::loadMixedVoiceBoundary(
        const GraphExecutionPlan& plan,
        size_t frameCount) const {
    const auto loadBuffer = [&](int bufferIndex) {
        if (bufferIndex < 0
                || (size_t) bufferIndex >= bufferSlots.size()
                || (size_t) bufferIndex >= voiceMixSlots.size()) {
            return;
        }
        const auto& mixed = voiceMixSlots[(size_t) bufferIndex];
        auto& destination = bufferSlots[(size_t) bufferIndex];
        destination.domain = mixed.domain;
        destination.channelLayout = mixed.channelLayout;
        destination.block.samples.resize(frameCount);
        Buffer<float>(
                const_cast<float*>(mixed.block.samples.data()),
                (int) frameCount).copyTo(Buffer<float>(
                        destination.block.samples.data(),
                        (int) frameCount));
        if (mixed.isStereo()) {
            destination.secondaryBlock.samples.resize(frameCount);
            Buffer<float>(
                    const_cast<float*>(mixed.secondaryBlock.samples.data()),
                    (int) frameCount).copyTo(Buffer<float>(
                            destination.secondaryBlock.samples.data(),
                            (int) frameCount));
        } else {
            destination.secondaryBlock.samples.resize(0);
        }
    };
    loadBuffer(plan.globalInputBufferIndex);
}

GraphAudioExecutor::PreparedVoice::OscillatorRegion*
GraphAudioExecutor::oscillatorRegionForStep(
        PreparedVoice& voice,
        size_t stepIndex) {
    return stepIndex < voice.oscillatorRegionByStep.size()
            ? voice.oscillatorRegionByStep[stepIndex]
            : nullptr;
}

void GraphAudioExecutor::renderOscillatorRegion(
        PreparedVoice::OscillatorRegion& region,
        const AudioVoiceContext& voice,
        AudioProcessTiming timing,
        const SignalPayload* signalBuffers,
        size_t signalBufferCount,
        size_t frameCount,
        SignalPayload& output,
        OscillatorRegionPerformanceCounts* performanceCounts) {
    Buffer<float> left(output.block.samples.data(), (int) frameCount);
    Buffer<float> right(output.secondaryBlock.samples.data(), (int) frameCount);
    left.zero();
    right.zero();
    Buffer<float> pitchEnvelope;
    if (!region.pitchEnvelopeUnitValues.empty()) {
        pitchEnvelope = {
                region.pitchEnvelopeUnitValues.data(),
                (int) region.pitchEnvelopeUnitValues.size()
        };
    }

    const int oscillatorNoteNumber = voice.oscillatorNoteNumber >= 0
            ? voice.oscillatorNoteNumber
            : voice.controls.noteNumber;
    const auto renderSegment = [&](size_t start, size_t count) {
        if (!region.active || count == 0) {
            return;
        }
        const PreparedOscillatorProcessContext context {
                &voice,
                signalBuffers,
                signalBufferCount,
                frameCount,
                start,
                region.voiceSamplePosition,
                timing,
                oscillatorNoteNumber + region.midiNoteOffset,
                voice.controls.velocity,
                pitchEnvelope,
                left.section((int) start, (int) count),
                right.section((int) start, (int) count),
                performanceCounts
        };
        const uint64_t startedAt = performanceCounts == nullptr
                ? 0
                : AudioPerformanceMetrics::timestampMicroseconds();
        const bool rendered = region.processor->process(context);
        if (performanceCounts != nullptr) {
            performanceCounts->regionDurationMicroseconds
                    += AudioPerformanceMetrics::timestampMicroseconds() - startedAt;
            ++performanceCounts->regionRenderCount;
        }
        jassert(rendered);
        region.voiceSamplePosition += count;
    };
    const auto applyEvent = [&](const NoteLifecycleEvent& event) {
        if (event.type != NoteLifecycleType::NoteOff) {
            region.processor->reset();
            region.voiceSamplePosition = 0;
            region.active = event.type == NoteLifecycleType::NoteOn;
        }
        region.processor->applyLifecycleEvent(event);
    };

    size_t rendered = 0;
    for (const auto& event : voice.events) {
        if (event.voiceIndex != voice.voiceIndex) {
            continue;
        }
        const size_t eventOffset = std::min(event.sampleOffset, frameCount);
        if (eventOffset < rendered) {
            continue;
        }
        renderSegment(rendered, eventOffset - rendered);
        applyEvent(event);
        rendered = eventOffset;
    }
    renderSegment(rendered, frameCount - rendered);
}

size_t GraphAudioExecutor::preparationCount(const String& nodeId, int voiceIndex) const {
    return processorCache.preparationCount(nodeId, voiceIndex);
}

size_t GraphAudioExecutor::serviceNonRealtimePreparation() const {
    return processorCache.serviceNonRealtimePreparation();
}

size_t GraphAudioExecutor::preparedBlockStorageValueCount() const {
    return (size_t) workArena.blockMemory.size()
            + (size_t) voiceMixArena.blockMemory.size();
}

size_t GraphAudioExecutor::preparedGridStorageValueCount() const {
    return (size_t) workArena.gridMemory.size()
            + (size_t) voiceMixArena.gridMemory.size();
}

bool GraphAudioExecutor::hasActiveVoiceTail(int voiceIndex) const {
    return hasVoiceTailProcessor(voiceIndex, true);
}

bool GraphAudioExecutor::hasVoiceTailProcessor(int voiceIndex) const {
    return hasVoiceTailProcessor(voiceIndex, false);
}

size_t GraphAudioExecutor::oscillatorFrameRenderCount(int voiceIndex) const {
    const auto found = preparedVoices.find(voiceIndex);
    if (found == preparedVoices.end()) {
        return 0;
    }
    size_t count = 0;
    for (const auto& region : found->second.oscillatorRegions) {
        if (region != nullptr && region->processor != nullptr) {
            count += region->processor->frameRenderCount();
        }
    }
    return count;
}

bool GraphAudioExecutor::hasVoiceTailProcessor(int voiceIndex, bool activeOnly) const {
    const auto found = preparedVoices.find(voiceIndex);
    if (found == preparedVoices.end() || found->second.plan == nullptr) {
        return false;
    }

    for (NodeAudioProcessor* processor : found->second.tailProcessors) {
        if (processor != nullptr
                && (!activeOnly || processor->isVoiceActive())) {
            return true;
        }
    }
    return false;
}

void GraphAudioExecutor::removeUnreferencedProcessors() const {
    std::unordered_set<NodeAudioProcessor*> referenced;
    for (const auto& [voiceIndex, voice] : preparedVoices) {
        ignoreUnused(voiceIndex);
        for (NodeAudioProcessor* processor : voice.processors) {
            if (processor != nullptr) {
                referenced.insert(processor);
            }
        }
    }
    processorCache.retain(referenced);
}

}
