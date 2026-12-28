#include <algorithm>
#include <utility>

#include <App/AppConstants.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Multisample.h>

#include "EnvelopeEditorState.h"
#include "CycleEnvelopeDefaults.h"
#include "CycleLayerGroups.h"
#include "EnvelopeGraphicSource.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../Util/CycleEnums.h"

EnvelopeEditorState::EnvelopeEditorState(SingletonRepo& repo, std::function<void()> beforeBindingChange,
        BeforeLayerRemoval beforeLayerRemoval) :
        repo                (repo)
    ,   beforeBindingChange (std::move(beforeBindingChange))
    ,   beforeLayerRemoval  (std::move(beforeLayerRemoval)) {
}

const std::array<int, 4>& EnvelopeEditorState::groupOrder() {
    static constexpr std::array<int, 4> order { LayerGroups::GroupVolume, LayerGroups::GroupScratch,
                                              LayerGroups::GroupPitch, LayerGroups::GroupWavePitch };
    return order;
}

MeshLibrary& EnvelopeEditorState::library() const {
    return repo.get<MeshLibrary>("MeshLibrary");
}

int EnvelopeEditorState::currentGroup() const {
    return repo.get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentEnvGroup);
}

int EnvelopeEditorState::groupIndex() const {
    const auto& order = groupOrder();
    const auto found = std::find(order.begin(), order.end(), currentGroup());
    return found == order.end() ? -1 : static_cast<int>(found - order.begin());
}

bool EnvelopeEditorState::hasGroup(int group) const {
    const auto& order = groupOrder();
    return std::find(order.begin(), order.end(), group) != order.end()
            && juce::isPositiveAndBelow(group, library().getNumGroups());
}

int EnvelopeEditorState::currentLayer() const {
    return hasGroup(currentGroup()) ? library().getCurrentIndex(currentGroup()) : -1;
}

int EnvelopeEditorState::layerCount() const {
    return hasGroup(currentGroup()) ? library().getLayerGroup(currentGroup()).size() : 0;
}

bool EnvelopeEditorState::groupAvailable(int group) const {
    return hasGroup(group) && (group != LayerGroups::GroupWavePitch
            || repo.get<Multisample>("Multisample").getCurrentSample() != nullptr);
}

bool EnvelopeEditorState::anyActive(int group, int* layerVisits) const {
    if (!hasGroup(group)) {
        return false;
    }
    if (group == LayerGroups::GroupWavePitch) {
        return groupAvailable(group);
    }
    for (const auto& layer : library().getLayerGroup(group).layers) {
        if (layerVisits != nullptr) {
            ++*layerVisits;
        }
        if (layer.props != nullptr && layer.props->active) {
            return true;
        }
    }
    return false;
}

bool EnvelopeEditorState::enabled() const {
    return EnvelopeGraphicSource(repo).isCurrentActive();
}

bool EnvelopeEditorState::enableAvailable() const {
    return configurable();
}

bool EnvelopeEditorState::configurable() const {
    return hasGroup(currentGroup()) && currentGroup() != LayerGroups::GroupWavePitch
            && library().getCurrentEnvProps(currentGroup()) != nullptr;
}

bool EnvelopeEditorState::configurationActive() const {
    return configurable() && library().getCurrentEnvProps(currentGroup())->isOperating();
}

bool EnvelopeEditorState::tempoSynced() const {
    return configurable() && library().getCurrentEnvProps(currentGroup())->tempoSync;
}

bool EnvelopeEditorState::canMutateLayers() const {
    return currentGroup() == LayerGroups::GroupScratch && library().canMutateLayers(currentGroup());
}

bool EnvelopeEditorState::scratchAffectsCurrent(int group) const {
    if (currentGroup() != LayerGroups::GroupScratch) {
        return false;
    }
    const auto* props = library().getCurrentProps(group);
    return props != nullptr && props->scratchChan == currentLayer();
}

EnvelopeEditorState::Target EnvelopeEditorState::target() const {
    return hasGroup(currentGroup()) ? library().currentLayerTarget(currentGroup()) : Target {};
}

EnvelopeEditorState::Target EnvelopeEditorState::selectionTarget(const Target& context, int index) const {
    return matches(context) ? library().layerTarget(context, index) : Target {};
}

bool EnvelopeEditorState::matches(const Target& candidate) const {
    return hasGroup(currentGroup()) && candidate.group == currentGroup() && library().isCurrentLayerTarget(candidate);
}

std::vector<EnvelopeEditorState::MenuItem> EnvelopeEditorState::configurationItems() const {
    return configurationItems(currentGroup());
}

std::vector<EnvelopeEditorState::MenuItem> EnvelopeEditorState::configurationItems(int group) const {
    if (!hasGroup(group) || group == LayerGroups::GroupWavePitch || library().getCurrentEnvProps(group) == nullptr) {
        return {};
    }
    using Config = Configuration;
    const auto& props = *library().getCurrentEnvProps(group);
    std::vector<MenuItem> items;
    if (group == LayerGroups::GroupVolume) {
        items.push_back({ int(Config::Logarithmic), "Logarithmic", props.logarithmic });
    } else {
        items.push_back({ int(Config::Dynamic), "Dynamic while live", props.dynamic });
    }
    if (group == LayerGroups::GroupScratch) {
        items.push_back({ int(Config::Global), "Globally triggered", props.global });
    }
    items.push_back({ int(Config::SyncTempo), "Sync to host tempo", props.tempoSync });
    MenuItem scale { 0, "Duration scale" };
    constexpr std::array<int, 7> values { -16, -4, -2, 1, 2, 4, 16 };
    constexpr std::array<const char*, 7> labels { "1/16x", "1/4x", "1/2x", "1x", "2x", "4x", "16x" };
    for (size_t index = 0; index < values.size(); ++index) {
        scale.children.push_back({ int(Config::Scale1_16x) + int(index), labels[index], props.scale == values[index] });
    }
    items.push_back(std::move(scale));
    return items;
}

EnvelopeEditorState::Result EnvelopeEditorState::selectGroup(int group, bool force) {
    if (!hasGroup(group) || (!force && (group == currentGroup() || !groupAvailable(group)))) {
        return {};
    }
    if (beforeBindingChange) {
        beforeBindingChange();
    }
    repo.get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentEnvGroup) = group;
    library().getSelectedByType(group).clear();
    return { Selection };
}

EnvelopeEditorState::Result EnvelopeEditorState::stepGroup(int delta) {
    const int index = groupIndex();
    if (index < 0 || delta == 0) {
        return {};
    }
    const int next = index + (delta > 0 ? 1 : -1);
    return juce::isPositiveAndBelow(next, int(groupOrder().size())) ? selectGroup(groupOrder()[next]) : Result {};
}

EnvelopeEditorState::Result EnvelopeEditorState::selectLayer(int index) {
    const auto context = target();
    return index == context.layer ? Result {} : selectLayer(context, selectionTarget(context, index));
}

EnvelopeEditorState::Result EnvelopeEditorState::selectLayer(const Target& context, const Target& destination) {
    if (!matches(context) || context.group != destination.group || !library().isLayerTarget(destination)) {
        return {};
    }
    if (beforeBindingChange) {
        beforeBindingChange();
    }
    return library().setCurrentIndex(context, destination, true) ? Result { Selection } : Result {};
}

EnvelopeEditorState::Result EnvelopeEditorState::addLayer() {
    if (!canMutateLayers()) {
        return {};
    }
    if (beforeBindingChange) {
        beforeBindingChange();
    }
    if (!library().addLayer(currentGroup())) {
        return {};
    }
    auto* mesh = library().getEnvMesh(currentGroup(), layerCount() - 1);
    const auto minimumLength = static_cast<float>(repo.get<AppConstants>("AppConstants")
            .getRealAppConstant(Constants::MinLineLength));
    CycleEnvelopeDefaults::initialiseIfNeeded(mesh, CycleEnvelopeDefaults::Kind::Scratch,
            repo.getMorphPosition(), minimumLength);
    return finishMembershipChange(false);
}

EnvelopeEditorState::Result EnvelopeEditorState::removeLayer() {
    if (!canMutateLayers() || !juce::isPositiveAndBelow(currentLayer(), layerCount())) {
        return {};
    }
    const auto removing = beforeLayerRemoval;
    const auto context = removing ? target() : Target {};
    auto* durable = removing ? library().getCurrentMesh(context.group) : nullptr;
    if (beforeBindingChange) {
        beforeBindingChange();
    }
    if (removing && (!canMutateLayers() || !matches(context) || durable == nullptr
            || library().getCurrentMesh(context.group) != durable
            || !removing(context, *durable) || !canMutateLayers() || !matches(context)
            || library().getCurrentMesh(context.group) != durable)) {
        return {};
    }
    library().getSelectedByType(currentGroup()).clear();
    // The legacy return value distinguishes reset-last from erase, not success.
    library().removeLayerKeepingOne(currentGroup(), currentLayer());
    return finishMembershipChange(true);
}

EnvelopeEditorState::Result EnvelopeEditorState::finishMembershipChange(bool removing) {
    repo.get<SynthAudioSource>("SynthAudioSource").setEnvelopeMeshes(false);
    auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
    bool global = removing && currentLayer() == 0;
    global |= layers.validateSpectralScratchChannels();
    global |= layers.validateTimeScratchChannels();
    library().layerChanged(LayerGroups::GroupScratch, -1);
    return { Structure, true, global };
}

EnvelopeEditorState::Result EnvelopeEditorState::toggleEnabled() {
    if (!enableAvailable()) {
        return {};
    }
    auto& props = *library().getCurrentEnvProps(currentGroup());
    props.active = !props.active;
    return { Enablement, true };
}

EnvelopeEditorState::Result EnvelopeEditorState::chooseConfiguration(const Target& candidate, int id) {
    if (!matches(candidate) || !configurable()) {
        return {};
    }
    auto& props = *library().getCurrentEnvProps(currentGroup());
    using Config = Configuration;
    constexpr std::array<int, 7> scales { -16, -4, -2, 1, 2, 4, 16 };
    const int scaleIndex = id - int(Config::Scale1_16x);
    if (juce::isPositiveAndBelow(scaleIndex, int(scales.size()))) {
        if (props.scale == scales[scaleIndex]) {
            return {};
        }
        props.scale = scales[scaleIndex];
        return { Duration, true, true };
    }
    switch (static_cast<Config>(id)) {
        case Config::Dynamic:
            if (currentGroup() == LayerGroups::GroupVolume) {
                return {};
            }
            props.dynamic = !props.dynamic;
            return { Properties, true };
        case Config::SyncTempo:
            props.tempoSync = !props.tempoSync;
            return { Duration, true };
        case Config::Global:
            if (currentGroup() != LayerGroups::GroupScratch) {
                return {};
            }
            props.global = !props.global;
            repo.get<SynthAudioSource>("SynthAudioSource").setPendingGlobalChange();
            return { Properties, true };
        case Config::Logarithmic:
            if (currentGroup() != LayerGroups::GroupVolume) {
                return {};
            }
            props.logarithmic = !props.logarithmic;
            return { Grid, true };
        default:
            return {};
    }
}
