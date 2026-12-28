#include "Runtime/PreviewMorphBinding.h"

#include "Nodes/Control/ModulationSource.h"
#include "Nodes/Control/ModulationTriple.h"

namespace CycleV2 {

namespace {

bool isMorphAxis(const String& portId) {
    return portId == "yellow" || portId == "red" || portId == "blue";
}

}

std::vector<PreviewMorphTarget> PreviewMorphBinding::fromPlan(
        const GraphExecutionPlan& plan) {
    std::vector<PreviewMorphTarget> targets;
    // Preserve step order so the dispatcher can apply both Envelope axes together.
    for (const auto& step : plan.steps) {
        if (step.kind != NodeKind::TrilinearMesh && step.kind != NodeKind::Envelope) {
            continue;
        }
        for (const auto& input : step.inputs) {
            if (!isMorphAxis(input.destPortId)) {
                continue;
            }
            const auto* source = modulationSourceFor(plan, input);
            if (source == nullptr) {
                continue;
            }
            if (source->mode == ModulationSourceMode::KeyScale) {
                targets.push_back({ step.nodeId, input.destPortId,
                        PreviewMorphControl::KeyScale });
            } else if (const auto controller = ModulationSource::controllerFor(*source)) {
                targets.push_back({ step.nodeId, input.destPortId,
                        *controller == 1
                                ? PreviewMorphControl::ModWheel
                                : PreviewMorphControl::MidiController,
                        *controller });
            }
        }
    }
    return targets;
}

}
