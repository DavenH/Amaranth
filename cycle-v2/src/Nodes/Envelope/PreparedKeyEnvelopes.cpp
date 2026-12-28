#include "Nodes/Envelope/PreparedKeyEnvelopes.h"

#include <algorithm>

#include "Graph/GraphCompiler.h"
#include "Nodes/Control/ModulationTriple.h"
#include "Nodes/Envelope/EnvelopeConfiguration.h"

namespace CycleV2 {

namespace {

bool usesKeyAndController(const GraphExecutionPlan& plan, const GraphExecutionStep& step) {
    bool key = false;
    bool controller = false;
    for (const auto& input : step.inputs) {
        const auto* source = modulationSourceFor(plan, input);
        if (source == nullptr) {
            continue;
        }
        const auto mode = source->mode;
        if (input.destPortId == "red") {
            key = mode == ModulationSourceMode::KeyScale;
        } else if (input.destPortId == "blue") {
            controller = mode == ModulationSourceMode::ModWheel || mode == ModulationSourceMode::MidiController;
        }
    }
    return key && controller;
}

}

void PreparedKeyEnvelopes::prepare(GraphExecutionPlan& plan) {
    for (auto& step : plan.steps) {
        if (step.audioRole != AudioModuleRole::Envelope || !usesKeyAndController(plan, step)) {
            continue;
        }
        const auto* configuration = dynamic_cast<const EnvelopeConfiguration*>(step.configuration.value.get());
        if (configuration == nullptr || !configuration->enabled || configuration->dimensionCount != 2
                || configuration->cycleGuideRequired || !configuration->lowResolution) {
            continue;
        }
        const int cubes = configuration->mesh->getNumCubes();
        // Small meshes are cheap to bake. Bound the setup cost to one
        // dense, low-resolution pitch mesh per graph.
        if (cubes < 32 || cubes > 128 || !std::any_of(
                plan.voiceContexts.begin(), plan.voiceContexts.end(),
                [&](const auto& voice) { return voice.pitchEnvelopeNodeId == step.nodeId; })) {
            continue;
        }
        auto bank = std::make_shared<PreparedKeyEnvelopes>();
        if (bank->build(configuration->realtimePlan)) {
            auto prepared = std::make_shared<EnvelopeConfiguration>(*configuration);
            prepared->keyEnvelopes = std::move(bank);
            step.configuration.value = std::move(prepared);
            return;
        }
    }
}

bool PreparedKeyEnvelopes::build(const Rasterization::RealtimeEnvelopePlan& plan) {
    time = plan.request.morph.time;
    auto request = plan.request;
    request.morph.blue.setValueDirect(0.f);
    VertCube::ReductionData reduction;
    // Playback needs the intercepts and baked waveform. Reuse the curve
    // construction scratch across keys instead of retaining it in each entry.
    std::vector<Curve> displayCurves;
    std::vector<Curve> loopCurves;
    for (int i = 0; i < keyCount; ++i) {
        auto& entry = entries[(size_t) i];
        entry.red = ModulationSource::normalizeKey(
                Constants::LowestMidiNote + i, Constants::LowestMidiNote, Constants::HighestMidiNote);
        request.morph.red.setValueDirect(entry.red);
        displayCurves.swap(entry.display.curves);
        loopCurves.swap(entry.loop.curves);
        entry.markers = Rasterization::materializeEnvelope(
                *plan.mesh, request, plan.guideCurveProvider, plan.offsetSeeds,
                Rasterization::EnvelopePaddingContext::NormalState, entry.display, entry.loop, reduction);
        displayCurves.swap(entry.display.curves);
        loopCurves.swap(entry.loop.curves);
        if (!entry.markers.sampleable) {
            return false;
        }
    }
    return true;
}

const PreparedKeyEnvelopes::Entry* PreparedKeyEnvelopes::find(const MorphPosition& morph) const {
    const float red = morph.red;
    if (morph.time != time || morph.blue != 0.f || !(red >= 0.f && red <= 1.f)) {
        return nullptr;
    }
    const auto& entry = entries[(size_t) juce::roundToInt(red * (keyCount - 1))];
    return red == entry.red ? &entry : nullptr;
}

}
