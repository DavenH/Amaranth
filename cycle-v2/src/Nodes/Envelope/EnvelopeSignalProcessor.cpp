#include "Nodes/Envelope/EnvelopeSignalProcessor.h"
#include "Runtime/PreviewTraversal.h"
#include "Runtime/MorphInputs.h"
#include <Curve/Rasterization/PreparedMeshSlice.h>

#include <algorithm>

#include <Curve/Rasterization/Policies/Curves/CurvePolicies.h>
#include <Util/Arithmetic.h>

#include "Graph/NodeParameterMap.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Guide/GuideCurveMeshPreparation.h"

namespace CycleV2 {

namespace {

std::shared_ptr<const EnvelopeConfiguration> prepareEnvelopeConfiguration(
        const String& name,
        const EnvelopeMesh& meshState,
        const MorphPosition& morph,
        int dimensionCount,
        float level,
        bool logarithmic,
        bool enabled,
        float neutralValue,
        bool lowResolution,
        bool volumePurpose,
        bool declick,
        const NodeGraph* graph,
        const String& nodeId) {
    auto result = std::make_shared<EnvelopeConfiguration>();
    result->mesh = std::shared_ptr<EnvelopeMesh>(
            new EnvelopeMesh(name + "Mesh"),
            [](EnvelopeMesh* mesh) {
                mesh->destroy();
                delete mesh;
            });

    result->mesh->deepCopy(&meshState);
    size_t guideAssignmentCount = 0;
    if (graph != nullptr) {
        auto guides = GuideCurveMeshPreparation::apply(
                *result->mesh,
                *graph,
                nodeId,
                GuideCurveTargetKind::EnvelopeCubeComponent);
        guideAssignmentCount = guides.assignmentCount;
        result->randomizedCycleGuide = enabled && lowResolution && guides.randomizedComponent;
        result->guideCurveProvider = std::move(guides.provider);
    }

    result->rasterizer = std::make_shared<EnvRasterizer>(
            result->guideCurveProvider.get(), name + "Rasterizer");
    result->rasterizer->setMesh(result->mesh.get());
    if (dimensionCount == 0) {
        result->staticSlice = std::make_shared<const Rasterization::PreparedMeshSlice>(
                Rasterization::PreparedMeshSlice::forMesh(*result->mesh, morph, Vertex::Time));
    }
    result->rasterizer->setDimensionality(dimensionCount, result->staticSlice.get());
    result->rasterizer->setMorphPosition(morph);
    result->rasterizer->setLowresCurves(lowResolution);
    result->rasterizer->setCalcDepthDimensions(false);
    result->rasterizer->renderWaveformOnly(result->mesh.get(), 0.f);
    result->rasterizer->validateState();

    if (!result->rasterizer->canRasterizeWaveform()) {
        return {};
    }

    result->level = level;
    result->morph = morph;
    result->dimensionCount = dimensionCount;
    result->logarithmic = logarithmic;
    result->enabled = enabled;
    result->lowResolution = lowResolution;
    result->cycleGuideRequired = lowResolution && guideAssignmentCount > 0;
    result->neutralValue = neutralValue;
    result->volumePurpose = volumePurpose;
    result->declick = declick;

    result->realtimePlan.mesh = result->mesh.get();
    result->realtimePlan.request.morph = morph;
    result->realtimePlan.request.dimensionCount = dimensionCount;
    result->realtimePlan.request.preparedSlice = result->staticSlice.get();
    result->realtimePlan.request.cyclic = false;
    result->realtimePlan.request.xMinimum = 0.f;
    result->realtimePlan.request.xMaximum = 10.f;
    result->realtimePlan.request.lowResCurves = lowResolution;
    result->realtimePlan.request.calcDepthDimensions = false;
    result->realtimePlan.request.prepareIntegrals = false;
    result->realtimePlan.guideCurveProvider = result->guideCurveProvider.get();
    result->realtimePlan.capacity = Rasterization::envelopeMaterializationCapacity(
            *result->mesh,
            result->realtimePlan.request,
            result->realtimePlan.guideCurveProvider);
    if (!result->realtimePlan.capacity.isSupported()) {
        return {};
    }
    if (result->cycleGuideRequired) {
        result->cycleRealtimePlan = result->realtimePlan;
        result->cycleRealtimePlan.request.decoupleComponentDeforms = true;
        result->cycleRealtimePlan.capacity = Rasterization::envelopeMaterializationCapacity(
                *result->mesh,
                result->cycleRealtimePlan.request,
                result->cycleRealtimePlan.guideCurveProvider);
        if (!result->cycleRealtimePlan.capacity.isSupported()) {
            return {};
        }
    }
    return result;
}

}

EnvelopeSignalProcessor::EnvelopeSignalProcessor() {
    props.active = true;
}

std::shared_ptr<const EnvelopeConfiguration> EnvelopeSignalProcessor::buildConfiguration(
        const std::vector<NodeParameter>& parameters,
        const NodeModelStatePtr& model,
        const NodeGraph* graph,
        const String& nodeId) {
    if (Curve::table == nullptr) {
        Curve::calcTable();
    }
    Rasterization::TransferTable::values();

    const NodeModelStatePtr modelToUse = model != nullptr
            ? model
            : CurveNodeDomainCodec(NodeKind::Envelope).createDefault();
    const auto typedModel = std::dynamic_pointer_cast<const CurveNodeModelState>(modelToUse);
    const EnvelopeNodeModel* envelope = typedModel != nullptr ? typedModel->envelope() : nullptr;
    if (envelope == nullptr) {
        return {};
    }
    const NodeParameterMap parameterMap(parameters);
    const String purpose = parameterMap.stringValue("purpose", "control");
    const bool volumePurpose = purpose == "volume";
    return prepareEnvelopeConfiguration(
            "CycleV2EnvelopeConfiguration",
            envelope->getMesh(),
            { parameterMap.floatValue("yellow", 0.f),
                    parameterMap.floatValue("red", 0.5f),
                    parameterMap.floatValue("blue", 0.5f) },
            parameterMap.intValue("dimensionCount", 0),
            parameterMap.floatValue("level", 1.f),
            parameterMap.boolValue("logarithmic", false),
            parameterMap.boolValue("enabled", true),
            volumePurpose ? 1.f : (purpose == "pitch" ? 0.5f : 0.f),
            purpose == "pitch" || purpose == "scratch",
            volumePurpose,
            volumePurpose && parameterMap.boolValue("declick", false),
            graph,
            nodeId);
}

void EnvelopeSignalProcessor::prepareExecution(const AudioExecutionSpec& spec) {
    const size_t maximumColumns = std::max(defaultTraversalColumns, spec.maximumFrameCount);
    traversalMemory.ensureSize((int) (2 * maximumColumns));
    const double sampleRate = spec.sampleRate > 0.
            ? spec.sampleRate
            : CycleDsp::VoiceDeclick::legacySampleRate;
    attackDeclick.resize(CycleDsp::VoiceDeclick::attackSampleCount(sampleRate));
    releaseDeclick.resize(CycleDsp::VoiceDeclick::releaseSampleCount(sampleRate));
    CycleDsp::VoiceDeclick::prepareAttack(attackDeclick);
    CycleDsp::VoiceDeclick::prepareRelease(releaseDeclick);

    if (configuration == nullptr || pendingRevision == adoptedRevision) {
        return;
    }

    activeConfiguration = configuration;
    preparedKey = nullptr;
    hasPreparedMorph = false;
    const auto reference = activeConfiguration->rasterizer->preparedPlaybackView();
    const auto* workingSet = configuration->dimensionCount > 0 ? &reference : nullptr;
    if (!materializer.prepare(configuration->realtimePlan, workingSet)
            || (configuration->cycleGuideRequired
                    && !cycleMaterializer.prepare(configuration->cycleRealtimePlan, workingSet))) {
        activeConfiguration.reset();
        active = false;
        return;
    }
    if (configuration->dimensionCount == 0 && configuration->cycleGuideRequired
            && !cycleMaterializer.materialize(configuration->morph)) {
        activeConfiguration.reset();
        active = false;
        return;
    }
    playback.validate(reference);
    props.logarithmic = configuration->logarithmic;
    level = configuration->level;
    adoptedRevision = pendingRevision;
}

void EnvelopeSignalProcessor::adoptConfiguration(const PublishedNodeConfiguration& published) {
    if (published.revision == adoptedRevision || published.value == nullptr
            || published.value->role() != AudioModuleRole::Envelope) {
        return;
    }

    configuration = std::static_pointer_cast<const EnvelopeConfiguration>(published.value);
    pendingRevision = published.revision;
}

const EnvelopeConfiguration* EnvelopeSignalProcessor::preparedConfiguration() const {
    return activeConfiguration.get();
}

Rasterization::PreparedEnvelopePlaybackView EnvelopeSignalProcessor::preparedPlaybackView() const {
    if (preparedKey != nullptr) {
        const auto& plan = activeConfiguration->realtimePlan;
        return { preparedKey->display, preparedKey->loop,
                preparedKey->markers.loopIndex, preparedKey->markers.sustainIndex,
                plan.request.scalingMode, plan.guideCurveProvider, plan.request.noiseSeed };
    }
    if (materializer.hasPreparedEnvelope()) {
        return materializer.preparedPlaybackView();
    }
    return activeConfiguration->rasterizer->preparedPlaybackView();
}

Rasterization::PreparedEnvelopePlaybackView EnvelopeSignalProcessor::cycleEnvelopePlaybackView() const {
    if (activeConfiguration->cycleGuideRequired
            && cycleMaterializer.hasPreparedEnvelope()) {
        return cycleMaterializer.preparedPlaybackView();
    }
    return preparedPlaybackView();
}

bool EnvelopeSignalProcessor::prepareEnvelope(
        const AudioProcessContext& context,
        size_t sampleOffset,
        bool preservePlayback) {
    if (activeConfiguration == nullptr) {
        return false;
    }

    if (activeConfiguration->dimensionCount == 0) {
        return !activeConfiguration->cycleGuideRequired
                || cycleMaterializer.hasPreparedEnvelope();
    }
    const MorphInputs inputs { { inputAt(context, 2), inputAt(context, 0), inputAt(context, 1) } };
    const auto morph = inputs.resolve(activeConfiguration->morph,
            MorphDimensions(activeConfiguration->dimensionCount), sampleOffset);
    if (hasPreparedMorph
            && morph.time == preparedMorph.time
            && morph.red == preparedMorph.red
            && morph.blue == preparedMorph.blue) {
        // A retrigger starts a new playback generation even when the geometry is unchanged.
        if (!preservePlayback) {
            ++preparedGeneration;
        }
        return true;
    }
    const auto previous = preparedPlaybackView();
    const auto& keys = activeConfiguration->keyEnvelopes;
    const auto* key = keys != nullptr ? keys->find(morph) : nullptr;
    if (key == nullptr) {
        if (!materializer.stage(morph)
                || (activeConfiguration->cycleGuideRequired
                        && !cycleMaterializer.stage(morph))) {
            return false;
        }
        materializer.adoptStaged();
        if (activeConfiguration->cycleGuideRequired) {
            cycleMaterializer.adoptStaged();
        }
    }
    preparedKey = key;
    if (preservePlayback) {
        playback.adopt(previous, preparedPlaybackView());
    }
    preparedMorph = morph;
    hasPreparedMorph = true;
    ++preparedGeneration;
    return true;
}

void EnvelopeSignalProcessor::process(AudioProcessContext& context) {
    auto output = makeOutputPayload(context, 0);
    Buffer<float> outputBuffer = payloadBuffer(output, context.frameCount);
    outputBuffer.zero();

    const EnvelopeConfiguration* current = preparedConfiguration();
    if (current != nullptr && !current->enabled
            && !(current->volumePurpose && current->declick)) {
        outputBuffer.set(current->neutralValue);
        if (context.captureTraversalGrid) {
            publishTraversalGrid(
                    output,
                    context.traversalColumnCount,
                    context.workArena,
                    context.previewReleaseDuration, context.previewNoteOffTime);
        }
        publishSingleOutput(context, std::move(output));
        return;
    }

    const bool ready = current != nullptr;
    if (ready) {
        size_t rendered = 0;

        const auto& voice = processVoice(context);
        const bool lifecycleAtStart = std::any_of(
                voice.events.begin(), voice.events.end(), [&](const auto& event) {
                    return event.voiceIndex == voice.voiceIndex
                            && (event.sampleOffset == 0
                                    || event.type == NoteLifecycleType::NoteOn);
                });
        if (context.liveEnvelopeMorph && active && !released
                && current->enabled && !lifecycleAtStart) {
            prepareEnvelope(context, 0, true);
        }
        const double sampleRateIncrement = context.timing.sampleRate > 0.
                ? 1. / context.timing.sampleRate
                : 0.;
        const double routedTimeIncrement = current->volumePurpose
                        && voice.controls.normalizedVolumeEnvelopeTimeIncrement > 0.f
                ? voice.controls.normalizedVolumeEnvelopeTimeIncrement
                : voice.controls.normalizedVoiceTimeIncrement;
        const double normalizedTimeIncrement = routedTimeIncrement > 0.f
                ? (double) routedTimeIncrement
                : sampleRateIncrement;
        for (const auto& event : voice.events) {
            if (event.voiceIndex != voice.voiceIndex) {
                continue;
            }

            const size_t eventOffset = std::min(event.sampleOffset, context.frameCount);
            if (eventOffset < rendered) {
                continue;
            }

            renderSegment(outputBuffer, rendered, eventOffset - rendered, normalizedTimeIncrement);
            applyLifecycleEvent(event, context, eventOffset);
            rendered = eventOffset;
        }

        renderSegment(outputBuffer, rendered, context.frameCount - rendered, normalizedTimeIncrement);
    }

    auto* cursor = processVoice(context).playbackCursor;
    if (cursor != nullptr && cursor->nodeKey == context.nodeKey && ready) {
        cursor->setMorph(preparedMorph);
        cursor->envelopeTime = (float) playbackPosition();
        cursor->hasEnvelopeTime = active;
    }
    outputBuffer.mul(level);
    if (context.captureTraversalGrid) {
        publishTraversalGrid(
                output,
                context.traversalColumnCount,
                context.workArena,
                context.previewReleaseDuration, context.previewNoteOffTime);
    }
    publishSingleOutput(context, std::move(output));
}

void EnvelopeSignalProcessor::publishTraversalGrid(
        SignalPayload& output,
        size_t requestedColumns,
        const AudioProcessWorkArena* arena,
        double releaseDuration,
        double noteOffTime) {
    if (output.block.samples.empty()) {
        clearTraversalGrid(output.traversalGrid);
        return;
    }

    const size_t columns = requestedColumns > 0
            ? requestedColumns
            : std::max(defaultTraversalColumns, output.block.samples.size());
    traversalMemory.ensureSize((int) columns);
    Buffer<float> values = traversalMemory.place((int) columns);
    const EnvelopeConfiguration* current = preparedConfiguration();
    if (current == nullptr) {
        clearTraversalGrid(output.traversalGrid);
        return;
    }

    if (releaseDuration < 0.) {
        releaseDuration = current->enabled
                ? Rasterization::EnvelopePlaybackEngine::releaseDuration(preparedPlaybackView()) : 0.;
    }
    if (!current->enabled) {
        values.set(current->neutralValue);
    } else {
        const auto prepared = preparedPlaybackView();
        Rasterization::EnvelopePlaybackEngine traversalPlayback;
        traversalPlayback.ensureVoiceCount(1);
        traversalPlayback.setOneSamplePerCycle(true);
        traversalPlayback.validate(prepared);
        traversalPlayback.noteOn();
        MeshLibrary::EnvProps traversalProps;
        traversalProps.active = true;
        const PreviewTraversal traversal(columns, releaseDuration, noteOffTime);
        for (int column = 0; column < values.size(); ++column) {
            if (traversal.beginsRelease((size_t) column)) {
                traversalPlayback.noteOff(prepared);
            }
            traversalPlayback.renderToBuffer(
                    prepared,
                    1,
                    traversal.increment((size_t) column),
                    Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex,
                    traversalProps,
                    1.f);
            values[column] = traversalPlayback.sustainLevel(
                    Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex);
        }
        if (current->logarithmic) {
            Arithmetic::applyInvLogMapping(values, 30.f);
        }
        values.mul(level);
    }

    configureTraversalGrid(
            output.traversalGrid,
            columns,
            output.block.samples.size(),
            makeTraversalGridMetadata(
                    output.domain,
                    columns,
                    output.block.samples.size(),
                    TraversalGridAxis::Time,
                    TraversalGridAxis::Repeated),
            arena);

    output.traversalGrid.metadata.releaseDuration = releaseDuration;
    output.traversalGrid.metadata.noteOffTime = noteOffTime;
    const int rows = (int) output.traversalGrid.rows;
    for (size_t column = 0; column < columns; ++column) {
        Buffer<float>(
                output.traversalGrid.values.data() + column * output.traversalGrid.rows,
                rows).set(values[(int) column]);
    }
}

void EnvelopeSignalProcessor::applyLifecycleEvent(
        const NoteLifecycleEvent& event,
        const AudioProcessContext& context,
        size_t sampleOffset) {
    const EnvelopeConfiguration* current = preparedConfiguration();
    if (current == nullptr) {
        return;
    }

    switch (event.type) {
        case NoteLifecycleType::NoteOn:
            released = false;
            if (!prepareEnvelope(context, sampleOffset, false)) {
                active = false;
                fadingIn = false;
                fadingOut = false;
                break;
            }
            playback.noteOn();
            active = true;
            fadingIn = current->volumePurpose && current->declick;
            fadingOut = false;
            attackSamplePosition = 0;
            releaseSamplePosition = 0;
            break;

        case NoteLifecycleType::NoteOff:
            released = true;
            if (!current->enabled || !playback.noteOff(preparedPlaybackView())) {
                fadingOut = current->volumePurpose && current->declick;
                releaseSamplePosition = 0;
                active = fadingOut;
            }
            break;

        case NoteLifecycleType::Reset:
            released = true;
            playback.noteOn();
            active = false;
            fadingIn = false;
            fadingOut = false;
            break;
    }
}

void EnvelopeSignalProcessor::renderSegment(
        Buffer<float> output,
        size_t start,
        size_t count,
        double normalizedTimeIncrement) {
    if (!active || count == 0 || normalizedTimeIncrement <= 0.) {
        return;
    }

    const EnvelopeConfiguration* current = preparedConfiguration();
    if (current == nullptr) {
        return;
    }

    if (!current->enabled) {
        renderNeutralSegment(output, start, count);
        return;
    }

    const int releaseSamplesRemaining = current->volumePurpose
            ? playback.releaseSamplesRemaining(
                    preparedPlaybackView(),
                    normalizedTimeIncrement,
                    Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex,
                    props,
                    1.f)
            : -1;
    const bool stillActive = playback.renderToBuffer(
            preparedPlaybackView(),
            (int) count,
            normalizedTimeIncrement,
            Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex,
            props,
            1.f);
    Buffer<float> rendered = playback.output().withSize((int) count);
    const bool applyingReleaseDeclick = fadingOut;
    if (fadingIn) {
        applyAttackDeclick(rendered);
    } else if (fadingOut) {
        renderReleaseDeclick(rendered);
    } else if (current->volumePurpose) {
        CycleDsp::VoiceDeclick::applyReleaseTail(
                rendered,
                releaseDeclick,
                releaseSamplesRemaining);
    }
    rendered.copyTo(output.section((int) start, (int) count));
    active = applyingReleaseDeclick ? fadingOut : stillActive;
}

void EnvelopeSignalProcessor::renderNeutralSegment(
        Buffer<float> output,
        size_t start,
        size_t count) {
    if (!active || count == 0) {
        return;
    }

    Buffer<float> rendered = output.section((int) start, (int) count);
    rendered.set(1.f);
    if (fadingIn) {
        applyAttackDeclick(rendered);
    } else if (fadingOut) {
        renderReleaseDeclick(rendered);
    }
}

void EnvelopeSignalProcessor::applyAttackDeclick(Buffer<float> rendered) {
    const int samples = jmin(
            rendered.size(),
            attackDeclick.size() - attackSamplePosition);
    if (samples > 0) {
        rendered.withSize(samples).mul(
                attackDeclick.section(attackSamplePosition, samples));
        attackSamplePosition += samples;
    }
    fadingIn = attackSamplePosition < attackDeclick.size();
}

void EnvelopeSignalProcessor::renderReleaseDeclick(Buffer<float> rendered) {
    const int samples = jmin(
            rendered.size(),
            releaseDeclick.size() - releaseSamplePosition);
    if (samples > 0) {
        rendered.withSize(samples).mul(
                releaseDeclick.section(releaseSamplePosition, samples));
        releaseSamplePosition += samples;
    }
    if (samples < rendered.size()) {
        rendered.offset(samples).zero();
    }
    fadingOut = releaseSamplePosition < releaseDeclick.size();
    active = fadingOut;
}

}
