#include "PatchControls.h"

namespace CycleV2 {

bool Assignments::assignUtility(size_t index, const String& id) {
    if (index >= utilities.size() || (id.isNotEmpty() && utilities[index] != id
            && std::find(utilities.begin(), utilities.end(), id) != utilities.end())) {
        return false;
    }
    utilities[index] = id;
    return true;
}

PatchControls::PatchControls(GraphExecutionPlan& plan, const Assignments& ids) {
    for (const auto& edge : plan.configurationAttachments) {
        if (edge.attachmentType != AttachmentType::Unison || edge.sourceNodeId != ids.unison) {
            continue;
        }
        for (auto& voice : plan.voiceContexts) {
            if (voice.nodeId != edge.destNodeId) {
                continue;
            }
            auto config = std::dynamic_pointer_cast<const UnisonNodeConfiguration>(voice.unison);
            if (config && config->group.enabled) {
                group = config->group;
                individualMode = config->individualMode;
                if (!lanes) {
                    lanes = std::make_shared<CycleDsp::UnisonVoiceLayout>(voice.lanes);
                }
                voice.liveLanes = lanes;
            }
        }
    }
    for (auto& step : plan.steps) {
        auto& published = step.configuration.value;
        if (step.kind == NodeKind::ModulationSource) {
            const auto match = std::find(ids.utilities.begin(), ids.utilities.end(), step.nodeId);
            const auto source = std::dynamic_pointer_cast<const ModulationSourceConfiguration>(published);
            if (match != ids.utilities.end() && source && source->mode == ModulationSourceMode::Constant) {
                auto& target = utilities[(size_t) std::distance(ids.utilities.begin(), match)];
                target = std::make_shared<ModulationSourceConfiguration>(*source);
                if (step.ownershipScope != RuntimeOwnershipScope::Global) {
                    target->utilitySlot = (int) std::distance(ids.utilities.begin(), match);
                }
                published = target;
            }
        }
        if (step.nodeId == ids.delay && step.kind == NodeKind::Delay && published) {
            auto config = std::make_shared<DelayConfiguration>(
                    *std::static_pointer_cast<const DelayConfiguration>(published));
            delay = std::make_shared<DelayMix>(DelayMix { config->feedback, config->spin, config->wet });
            config->liveMix = delay;
            published = config;
        }
        if (step.nodeId == ids.reverb && step.kind == NodeKind::Reverb && published) {
            auto config = std::make_shared<ReverbConfiguration>(
                    *std::static_pointer_cast<const ReverbConfiguration>(published));
            reverb = std::make_shared<ReverbMix>(ReverbMix { config->wetLevel, config->width });
            config->liveMix = reverb;
            published = config;
        }
    }
}

PluginParameters::PluginParameters(AudioProcessor& processor) : CycleHostControls(processor) {
    auto output = std::make_unique<Group>("output", "Output", " / ");
    level = add(*output, "output.level", "Output Level", 1.f);
    processor.addParameterGroup(std::move(output));
}

void PluginParameters::resolveAssignments(Assignments& ids, const NodeGraph& graph, var* savedValues) {
    // Newly bound controls start at the node's value, even if the host saved
    // a different value while the slot was unused.
    auto* previous = (savedValues ? *savedValues : authored).getDynamicObject();
    const auto reset = [previous](Parameter* control) {
        if (previous) {
            previous->removeProperty(control->getParameterID());
        }
    };
    const auto bind = [&](String& id, NodeKind kind, std::initializer_list<Parameter*> controls) {
        if (const auto* saved = graph.findNode(id); saved && saved->kind == kind) {
            return;
        }
        id.clear();
        for (const auto& node : graph.getNodes()) {
            if (node.kind != kind) {
                continue;
            }
            id = node.id;
            for (auto* control : controls) {
                reset(control);
            }
            return;
        }
    };
    bind(ids.unison, NodeKind::Unison, { width, pan, phase, jitter });
    bind(ids.delay, NodeKind::Delay, { delayWet, feedback, spin });
    bind(ids.reverb, NodeKind::Reverb, { reverbWet, reverbWidth });

    // Reserve saved slots before assigning new constants in graph order.
    StringArray constants;
    for (const auto& node : graph.getNodes()) {
        if (node.kind == NodeKind::ModulationSource
                && ModulationSource::buildConfiguration(node.parameters)->mode == ModulationSourceMode::Constant) {
            constants.add(node.id);
        }
    }
    for (auto& id : ids.utilities) {
        if (!constants.contains(id)) {
            id.clear();
        }
    }
    for (const auto& id : constants) {
        const auto slot = std::find(ids.utilities.begin(), ids.utilities.end(), String());
        if (slot == ids.utilities.end()) {
            break;
        }
        const auto index = (size_t) std::distance(ids.utilities.begin(), slot);
        if (ids.assignUtility(index, id)) {
            reset(utilities[index]);
        }
    }
}

bool PluginParameters::refreshUtilityNames(const Assignments& ids, const NodeGraph& graph) {
    bool changed = false;
    for (size_t i = 0; i < utilities.size(); ++i) {
        const auto& id = ids.utilities[i];
        const auto* name = id.isEmpty() ? nullptr : graph.findNodeParameter(id, "displayName");
        changed |= utilities[i]->setDisplayName(name ? name->value : String());
    }
    return changed;
}

void PluginParameters::publishVoiceScope(const PatchControls& patch) {
    static_assert(Amaranth::VoiceModulation::slots == utilityCount);
    unsigned mask = 0;
    for (size_t i = 0; i < utilities.size(); ++i) {
        if (patch.utilities[i] && patch.utilities[i]->utilitySlot >= 0) {
            mask |= 1u << i;
        }
    }
    voiceScope.store(mask);
}

var PluginParameters::voiceTargets() const {
    Array<var> targets;
    const auto mask = voiceScope.load();
    for (size_t i = 0; i < utilities.size(); ++i) {
        if (mask & (1u << i)) {
            auto item = std::make_unique<DynamicObject>();
            item->setProperty("slot", (int) i);
            item->setProperty("id", utilities[i]->getParameterID());
            item->setProperty("name", utilities[i]->getName(100));
            targets.add(var(item.release()));
        }
    }
    return targets;
}

int PluginParameters::utilityIndex(const Parameter& parameter) const {
    const auto found = std::find(utilities.begin(), utilities.end(), &parameter);
    return found == utilities.end() ? -1 : (int) std::distance(utilities.begin(), found);
}

bool PluginParameters::isAssigned(const Parameter& parameter, const PatchControls& patch) const {
    if (const int index = utilityIndex(parameter); index >= 0) {
        return patch.utilities[(size_t) index] != nullptr;
    }
    if (&parameter == width || &parameter == pan || &parameter == phase || &parameter == jitter) {
        return patch.lanes && (!patch.individualMode || &parameter == width);
    }
    if (&parameter == delayWet || &parameter == feedback || &parameter == spin) {
        return patch.delay != nullptr;
    }
    if (&parameter == reverbWet || &parameter == reverbWidth) {
        return patch.reverb != nullptr;
    }
    return true;
}

void PluginParameters::apply(PatchControls& controls, RealtimeGraphRenderer& renderer) {
    if (blue->consumeChange()) {
        renderer.setModWheel(blue->get());
    }
    for (size_t i = 0; i < utilities.size(); ++i) {
        if (controls.utilities[i]) {
            controls.utilities[i]->constant = utilities[i]->get();
        }
    }
    renderer.setOutputGain(level->get());
    if (controls.lanes) {
        auto& group = controls.group;
        const float cents = width->get() * CycleDsp::maximumUnisonDetuneCents;
        if (group.detuneWidthCents != cents || group.panSpread != pan->get()
                || group.phaseSpread != phase->get() || group.jitter != jitter->get()) {
            group.detuneWidthCents = cents;
            group.panSpread = pan->get();
            group.phaseSpread = phase->get();
            group.jitter = jitter->get();
            if (controls.individualMode) {
                for (int i = 0; i < controls.lanes->order; ++i) {
                    auto& voice = controls.lanes->voices[(size_t) i];
                    voice.detuneCents = CycleDsp::UnisonCore::detuneCentsFromPosition(voice.detunePosition, cents);
                }
            } else {
                *controls.lanes = CycleDsp::UnisonCore::makeGroupLayout(group);
            }
        }
    }
    if (controls.delay) {
        *controls.delay = { feedback->get(), spin->get(), delayWet->get() };
    }
    if (controls.reverb) {
        *controls.reverb = { CycleDsp::reverbWetLevel(reverbWet->get()), reverbWidth->get() };
    }
}

var PluginParameters::snapshot() const {
    auto values = std::make_unique<DynamicObject>();
    for (const auto* control : all) {
        values->setProperty(control->getParameterID(), control->get());
    }
    return var(values.release());
}

bool PluginParameters::acceptsSnapshot(const var& values) const {
    if (!values.isObject() || values.getDynamicObject()->getProperties().size() != (int) all.size()) {
        return false;
    }
    for (const auto* control : all) {
        const auto& value = values[Identifier(control->getParameterID())];
        if ((!value.isDouble() && !value.isInt() && !value.isInt64())
                || !std::isfinite((double) value) || (double) value < 0. || (double) value > 1.) {
            return false;
        }
    }
    return true;
}

var PluginParameters::authoredValues(const PatchControls& patch) const {
    auto result = std::make_unique<DynamicObject>();
    const auto set = [&](Parameter* control, float value) {
        result->setProperty(control->getParameterID(), value);
    };
    set(blue, 0.f);
    for (size_t i = 0; i < utilities.size(); ++i) {
        set(utilities[i], patch.utilities[i] ? patch.utilities[i]->constant : 0.f);
    }
    set(level, 1.f);
    set(width, patch.group.detuneWidthCents / CycleDsp::maximumUnisonDetuneCents);
    set(pan, patch.group.panSpread);
    set(phase, patch.group.phaseSpread);
    set(jitter, patch.group.jitter);
    set(delayWet, patch.delay ? patch.delay->wet : 0.5f);
    set(feedback, patch.delay ? patch.delay->feedback : 0.5f);
    set(spin, patch.delay ? patch.delay->spin : 0.5f);
    set(reverbWet, patch.reverb ? patch.reverb->wetLevel / CycleDsp::reverbWetLevel(1.f) : 0.4f);
    set(reverbWidth, patch.reverb ? patch.reverb->width : 1.f);
    return var(result.release());
}

void PluginParameters::applyEdits(const PatchControls& patch) {
    const auto after = authoredValues(patch);
    for (auto* control : all) {
        const Identifier key(control->getParameterID());
        const float value = after[key];
        const bool changed = !authored.hasProperty(key) || value != (float) authored[key];
        if (changed && isAssigned(*control, patch) && control->get() != value) {
            control->beginChangeGesture();
            control->setValueNotifyingHost(value);
            control->endChangeGesture();
        }
    }
    authored = after;
}

void PluginParameters::restore(const PatchControls& patch, const var& values, bool notify) {
    authored = authoredValues(patch);
    for (auto* control : all) {
        const float fallback = authored[Identifier(control->getParameterID())];
        const auto value = (float) values.getProperty(control->getParameterID(), fallback);
        const auto normalized = std::isfinite(value) ? jlimit(0.f, 1.f, value) : fallback;
        if (notify && normalized != control->get()) {
            control->setValueNotifyingHost(normalized);
        } else {
            control->restore(normalized);
        }
    }
}

}
