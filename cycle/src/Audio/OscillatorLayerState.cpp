#include <cmath>
#include <limits>

#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "OscillatorLayerState.h"
#include "../App/CycleLayerGroups.h"
#include "../Util/CycleEnums.h"

OscillatorLayerState::OscillatorLayerState(SingletonRepo* repo, CriticalSection& audioGate) :
        SingletonAccessor (repo, "OscillatorLayerState")
    ,   library           (repo->get<MeshLibrary>("MeshLibrary"))
    ,   audioGate         (audioGate) {
}

OscillatorLayerState::Availability OscillatorLayerState::availability(ScanWork* work) const {
    const ScopedLock lock(library.getLock());
    ScanWork counts;
    Availability result;
    result.time = library.hasAnyValidLayers(LayerGroups::GroupTime, &counts.timeVisits);
    result.magnitude = hasSpectralLayer(LayerGroups::GroupSpect, result.time, &counts.magnitudeVisits);
    result.phase = hasSpectralLayer(LayerGroups::GroupPhase, result.time, &counts.phaseVisits);
    if (work != nullptr) {
        *work = counts;
    }
    return result;
}

bool OscillatorLayerState::hasTimeLayer() const {
    return library.hasAnyValidLayers(LayerGroups::GroupTime);
}

int OscillatorLayerState::activeCount(int group, int* layerVisits) const {
    jassert(isOscillatorGroup(group));
    return library.countActiveLayers(group, layerVisits);
}

int OscillatorLayerState::layerCount(int group) const {
    jassert(isOscillatorGroup(group));
    const ScopedLock lock(library.getLock());
    return library.getLayerGroup(group).size();
}

OscillatorLayerState::Snapshot OscillatorLayerState::snapshot(int group) const {
    const ScopedLock lock(library.getLock());
    return snapshotLocked(group);
}

OscillatorLayerState::Selection OscillatorLayerState::selection(int group) const {
    const ScopedLock lock(library.getLock());
    return isOscillatorGroup(group) && isPositiveAndBelow(group, library.getNumGroups())
            ? Selection { library.currentLayerTarget(group), library.getLayerGroup(group).size() } : Selection {};
}

OscillatorLayerState::Target OscillatorLayerState::selectionTarget(const Target& context, int index) const {
    return isOscillatorGroup(context.group) ? library.layerTarget(context, index) : Target {};
}

bool OscillatorLayerState::selectLayer(const Target& context, const Target& destination) {
    return isOscillatorGroup(context.group) && library.setCurrentIndex(context, destination, true);
}

OscillatorLayerState::Snapshot OscillatorLayerState::snapshotLocked(int group) const {
    if (!isOscillatorGroup(group) || !isPositiveAndBelow(group, library.getNumGroups())) {
        return {};
    }
    const auto& layers = library.getLayerGroup(group);
    const auto* props = properties(group, layers.current);
    if (props == nullptr) {
        return {};
    }
    const auto& layer = layers.layers[static_cast<std::size_t>(layers.current)];
    return { { library.getLoadGeneration(), layer.mutationStamp, group, layers.current },
             props->active, props->mode, modeApplicable(group), props->scratchChan, scratchActive(props->scratchChan),
             props->pan.getTargetValue(), props->range, group != LayerGroups::GroupTime };
}

bool OscillatorLayerState::matchesTarget(const Target& target) const {
    return isOscillatorGroup(target.group) && library.isLayerTarget(target)
            && properties(target.group, target.layer) != nullptr;
}

bool OscillatorLayerState::parameterApplicable(int group, Parameter parameter) {
    return isOscillatorGroup(group) && (parameter == Parameter::Pan
            || (parameter == Parameter::Range && group != LayerGroups::GroupTime));
}

double OscillatorLayerState::parameterValue(const MeshLibrary::Properties& props, Parameter parameter) {
    return parameter == Parameter::Pan ? props.pan.getTargetValue() : props.range;
}

std::optional<double> OscillatorLayerState::parameterValue(const Target& target, Parameter parameter) const {
    const ScopedLock lock(library.getLock());
    if (!matchesTarget(target) || !parameterApplicable(target.group, parameter)) {
        return {};
    }
    return parameterValue(*properties(target.group, target.layer), parameter);
}

OscillatorLayerState::ParameterChange OscillatorLayerState::setParameter(
        const Target& target, Parameter parameter, double value) {
    const ScopedLock audio(audioGate);
    const ScopedLock model(library.getLock());
    constexpr double maximum = std::numeric_limits<float>::max();
    if (!std::isfinite(value) || value < -maximum || value > maximum
            || !matchesTarget(target) || !parameterApplicable(target.group, parameter)) {
        return {};
    }
    const float storedValue = static_cast<float>(value);
    auto& props = *properties(target.group, target.layer);
    const double before = parameterValue(props, parameter);
    if (parameter == Parameter::Range) {
        props.range = storedValue;
    } else if (target.group == LayerGroups::GroupTime) {
        props.pan.setTargetValue(storedValue);
    } else {
        props.pan = storedValue;
    }
    return { true, parameterValue(props, parameter) != before };
}

bool OscillatorLayerState::isCurrentTarget(const Target& target) const {
    const ScopedLock lock(library.getLock());
    return matchesCurrent(target);
}

bool OscillatorLayerState::shouldRefreshParameterGraphics(const Target& target) const {
    const ScopedLock lock(library.getLock());
    if (!matchesTarget(target) || !properties(target.group, target.layer)->active) {
        return false;
    }
    const int stage = repo->get<Settings>("Settings").getGlobalSettingValue(AppSettings::ViewStage);
    return stage >= (target.group == LayerGroups::GroupTime ? ViewStages::PostEnvelopes : ViewStages::PostSpectrum);
}

OscillatorLayerState::ScratchTarget OscillatorLayerState::scratchTarget(int channel) const {
    const ScopedLock lock(library.getLock());
    return scratchTargetLocked(channel);
}

OscillatorLayerState::ScratchTarget OscillatorLayerState::scratchTargetLocked(int channel) const {
    const auto generation = library.getLoadGeneration();
    if (channel == CommonEnums::Null) {
        return { generation, 0, CommonEnums::Null };
    }
    if (!isPositiveAndBelow(LayerGroups::GroupScratch, library.getNumGroups())) {
        return {};
    }
    const auto& layers = library.getLayerGroup(LayerGroups::GroupScratch);
    return isPositiveAndBelow(channel, layers.size())
            ? ScratchTarget { generation, layers.layers[static_cast<std::size_t>(channel)].mutationStamp, channel }
            : ScratchTarget {};
}

bool OscillatorLayerState::scratchActive(int channel) const {
    return library.isScratchChannelActive(channel);
}

bool OscillatorLayerState::matchesScratch(const ScratchTarget& target) const {
    if (target.generation != library.getLoadGeneration() || target.channel < CommonEnums::Null) {
        return false;
    }
    if (target.channel == CommonEnums::Null) {
        return target.slot == 0;
    }
    const auto current = scratchTargetLocked(target.channel);
    if (current.channel < 0 || current.slot != target.slot) {
        return false;
    }
    return library.getLayer(LayerGroups::GroupScratch, target.channel).props != nullptr;
}

std::vector<OscillatorLayerState::ScratchChoice> OscillatorLayerState::scratchChoices() const {
    const ScopedLock lock(library.getLock());
    const int count = isPositiveAndBelow(LayerGroups::GroupScratch, library.getNumGroups())
            ? library.getLayerGroup(LayerGroups::GroupScratch).size() : 0;
    std::vector<ScratchChoice> result;
    result.reserve(static_cast<std::size_t>(count) + 1);
    result.push_back({ scratchTargetLocked(CommonEnums::Null), false });
    for (int channel = 0; channel < count; ++channel) {
        result.push_back({ scratchTargetLocked(channel), scratchActive(channel) });
    }
    return result;
}

bool OscillatorLayerState::modeApplicable(int group) {
    return group == LayerGroups::GroupSpect;
}

bool OscillatorLayerState::matchesCurrent(const Target& target) const {
    return matchesTarget(target) && library.getLayerGroup(target.group).current == target.layer;
}

bool OscillatorLayerState::shouldRefreshGraphics(int group, Edit edit) const {
    if (edit == Edit::Scratch) {
        return isOscillatorGroup(group);
    }
    if (edit == Edit::Mode) {
        return group == LayerGroups::GroupSpect || group == LayerGroups::GroupPhase;
    }
    const auto& settings = repo->get<Settings>("Settings");
    switch (group) {
        case LayerGroups::GroupTime:  return settings.getGlobalSettingValue(AppSettings::TimeEnabled) != 0;
        case LayerGroups::GroupSpect: return settings.getGlobalSettingValue(AppSettings::FilterEnabled) != 0;
        case LayerGroups::GroupPhase: return settings.getGlobalSettingValue(AppSettings::PhaseEnabled) != 0;
        default:                     return false;
    }
}

bool OscillatorLayerState::hasSpectralLayer(int groupId, bool haveTime, int* layerVisits) const {
    const auto& group = library.getLayerGroup(groupId);
    *layerVisits = 0;
    for (const auto& layer : group.layers) {
        ++*layerVisits;
        if (layer.hasActiveCrossSection()
                && (haveTime || groupId != LayerGroups::GroupSpect
                    || layer.props->mode == static_cast<int>(Mode::Additive))) {
            return true;
        }
    }
    return false;
}

bool OscillatorLayerState::isOscillatorGroup(int group) {
    return group == LayerGroups::GroupTime || group == LayerGroups::GroupSpect
            || group == LayerGroups::GroupPhase;
}

MeshLibrary::Properties* OscillatorLayerState::properties(int group, int index) const {
    if (!isOscillatorGroup(group)) {
        return nullptr;
    }
    auto& layers = library.getLayerGroup(group);
    return isPositiveAndBelow(index, layers.size()) ? layers.layers[index].props : nullptr;
}

bool OscillatorLayerState::clearInvalidScratchChannels(int group, int channelCount) {
    bool changed = false;
    for (auto& layer : library.getLayerGroup(group).layers) {
        if (layer.props->scratchChan >= channelCount) {
            layer.props->scratchChan = CommonEnums::Null;
            changed = true;
        }
    }
    return changed;
}

bool OscillatorLayerState::validateTimeScratchChannels() {
    const int channelCount = library.getLayerGroup(LayerGroups::GroupScratch).size();
    return clearInvalidScratchChannels(LayerGroups::GroupTime, channelCount);
}

bool OscillatorLayerState::validateSpectralScratchChannels() {
    const int channelCount = library.getLayerGroup(LayerGroups::GroupScratch).size();
    bool changed = clearInvalidScratchChannels(LayerGroups::GroupSpect, channelCount);
    changed |= clearInvalidScratchChannels(LayerGroups::GroupPhase, channelCount);
    return changed;
}

bool OscillatorLayerState::setActive(int group, int index, bool active) {
    const ScopedLock audio(audioGate);
    const ScopedLock model(library.getLock());
    return setActiveLocked(group, index, active);
}

bool OscillatorLayerState::setActive(const Target& target, bool active) {
    const ScopedLock audio(audioGate);
    const ScopedLock model(library.getLock());
    return matchesCurrent(target) && setActiveLocked(target.group, target.layer, active);
}

bool OscillatorLayerState::setActiveLocked(int group, int index, bool active) {
    auto* props = properties(group, index);
    if (props == nullptr || props->active == active) {
        return false;
    }
    props->active = active;
    return true;
}

bool OscillatorLayerState::setMode(int group, int index, int mode) {
    const ScopedLock audio(audioGate);
    const ScopedLock model(library.getLock());
    return setModeLocked(group, index, mode);
}

bool OscillatorLayerState::setMode(const Target& target, int mode) {
    const ScopedLock audio(audioGate);
    const ScopedLock model(library.getLock());
    return acceptsModeTarget(target, mode, false) && setModeLocked(target.group, target.layer, mode);
}

bool OscillatorLayerState::acceptsModeTarget(const Target& target, int mode, bool phaseAllowed) const {
    return (modeApplicable(target.group) || (phaseAllowed && target.group == LayerGroups::GroupPhase))
            && (mode == static_cast<int>(Mode::Additive) || mode == static_cast<int>(Mode::Subtractive))
            && matchesCurrent(target);
}

OscillatorLayerState::ModeCommandResult OscillatorLayerState::commandMode(const Target& target, int mode) {
    const ScopedLock audio(audioGate);
    const ScopedLock model(library.getLock());
    if (!acceptsModeTarget(target, mode, true)) {
        return {};
    }
    const bool changed = setModeLocked(target.group, target.layer, mode);
    return { true, changed, changed || mode == static_cast<int>(Mode::Subtractive) };
}

bool OscillatorLayerState::setModeLocked(int group, int index, int mode) {
    auto* props = group == LayerGroups::GroupTime ? nullptr : properties(group, index);
    if (props == nullptr || props->mode == mode) {
        return false;
    }
    props->mode = mode;
    return true;
}

OscillatorLayerState::ScratchResult OscillatorLayerState::setScratch(
        const Target& source, const ScratchTarget& destination, const std::function<void()>& onAccepted) {
    ScratchResult result;
    {
        const ScopedLock audio(audioGate);
        const ScopedLock model(library.getLock());
        if (!matchesCurrent(source) || !matchesScratch(destination)) {
            return {};
        }
        auto* props = properties(source.group, source.layer);
        if (props->scratchChan == destination.channel) {
            return {};
        }
        props->scratchChan = destination.channel;
        result = { true, destination.channel, scratchActive(destination.channel), source.group };
    }
    if (onAccepted) {
        onAccepted();
    }
    library.scratchRoutingChanged(result.sourceGroup, result.channel);
    return result;
}
