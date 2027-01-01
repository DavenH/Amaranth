#pragma once

#include <Audio/CycleHostControls.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>

#include "Graph/GraphCompiler.h"
#include "Nodes/Control/ModulationSource.h"
#include "Nodes/Delay/DelaySignalProcessor.h"
#include "Nodes/Effects/EffectSignalProcessors.h"
#include "Nodes/Unison/UnisonNode.h"
#include "Runtime/RealtimeGraphRenderer.h"

namespace CycleV2 {

constexpr size_t utilityCount = Amaranth::CycleHostControls::utilityCount;

struct Assignments {
    String unison { "unison" };
    String delay { "delay" };
    String reverb { "reverb" };
    std::array<String, utilityCount> utilities;

    bool assignUtility(size_t index, const String& id);
};

// Created before graph preparation. Only the renderer thread changes the mix
// and layout after publication. All voices see the same values within a block.
struct PatchControls {
    explicit PatchControls(GraphExecutionPlan& plan, const Assignments& ids);

    std::array<std::shared_ptr<ModulationSourceConfiguration>, utilityCount> utilities;
    CycleDsp::UnisonGroupConfiguration group;
    bool individualMode {};
    std::shared_ptr<CycleDsp::UnisonVoiceLayout> lanes;
    std::shared_ptr<DelayMix> delay;
    std::shared_ptr<ReverbMix> reverb;
};

class PluginParameters : private Amaranth::CycleHostControls {
public:
    explicit PluginParameters(juce::AudioProcessor& processor);

    void resolveAssignments(Assignments& ids, const NodeGraph& graph, var* savedValues = nullptr);
    bool refreshUtilityNames(const Assignments& ids, const NodeGraph& graph);
    void apply(PatchControls& controls, RealtimeGraphRenderer& renderer);
    void restore(const PatchControls& patch, const var& values, bool notify);
    void publishVoiceScope(const PatchControls&);
    std::atomic<bool> utilityBus {};
    var voiceTargets() const;
    var snapshot() const;
    bool acceptsSnapshot(const var& values) const;
    void applyEdits(const PatchControls& patch);

private:
    int utilityIndex(const Amaranth::HostParameter& parameter) const;
    bool isAssigned(const Amaranth::HostParameter& parameter, const PatchControls& patch) const;
    var authoredValues(const PatchControls& patch) const;

    Parameter* level {};
    var authored;
    std::atomic<unsigned> voiceScope {};
};

}
