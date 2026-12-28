#include <algorithm>

#include "GraphicRefreshPlan.h"
#include "../App/CycleLayerGroups.h"
#include "../Util/CycleEnums.h"

bool GraphicRefreshPlan::envelopeStageEnabled(int viewStage) {
    return viewStage >= ViewStages::PostEnvelopes;
}

GraphicRefreshPlan::GraphicRefreshPlan(const juce::Array<int>& meshTypes, int viewStage) {
    if (!envelopeStageEnabled(viewStage)) {
        return;
    }

    using namespace LayerGroups;
    for (int meshType : meshTypes) {
        switch (meshType) {
            case GroupTime:
                add(Target::Time);
                break;
            case GroupSpect:
            case GroupPhase:
                add(Target::Spectrum);
                break;
            case GroupVolume:
            case GroupPitch:
            case GroupWavePitch:
            case GroupScratch:
                add(Target::Envelope);
                if (meshType == GroupScratch) {
                    add(Target::Scratch);
                }
                break;
            default:
                break;
        }
    }
}

bool GraphicRefreshPlan::contains(Target target) const {
    return std::find(begin(), end(), target) != end();
}

void GraphicRefreshPlan::add(Target target) {
    if (!contains(target)) {
        targets[static_cast<std::size_t>(count++)] = target;
    }
}

void GraphicRefreshPlan::merge(const GraphicRefreshPlan& other) {
    for (auto target : other) {
        add(target);
    }
}
