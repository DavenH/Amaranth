#include <cmath>

#include <App/SingletonRepo.h>

#include "GuideCurveLevelState.h"
#include "GuideCurveRuntime.h"
#include "../App/CycleLayerGroups.h"

namespace {
    constexpr int group = LayerGroups::GroupGuideCurve;
    constexpr std::array<float GuideCurveTableParameters::*, 3> levels {
        &GuideCurveTableParameters::noiseLevel,
        &GuideCurveTableParameters::verticalOffsetLevel,
        &GuideCurveTableParameters::phaseOffsetLevel
    };

    double displayValue(const GuideCurveTableParameters& parameters, GuideCurveLevelState::Parameter parameter) {
        return sqrtf(parameters.*levels[static_cast<std::size_t>(parameter)]);
    }
}

GuideCurveLevelState::GuideCurveLevelState(SingletonRepo* repo, juce::CriticalSection& audioGate) :
        SingletonAccessor (repo, "GuideCurveLevelState")
    ,   library           (repo->get<MeshLibrary>("MeshLibrary"))
    ,   guides            (repo->get<GuideCurveRuntime>("GuideCurveRuntime"))
    ,   audioGate         (audioGate) {
}

bool GuideCurveLevelState::validParameter(Parameter parameter) {
    return juce::isPositiveAndBelow(static_cast<int>(parameter), static_cast<int>(levels.size()));
}

bool GuideCurveLevelState::matches(const Target& target) const {
    if (target.group != group || !library.isLayerTarget(target)
            || !juce::isPositiveAndBelow(target.layer, guides.size())) {
        return false;
    }
    const auto& layers = library.getLayerGroup(group);
    const auto& layer = layers.layers[static_cast<std::size_t>(target.layer)];
    return layers.availability == MeshLibrary::Availability::Available
            && layer.availability == MeshLibrary::Availability::Available
            && layer.safeForGuidePreparation && layer.mesh != nullptr;
}

GuideCurveLevelState::Snapshot GuideCurveLevelState::snapshot() const {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const GuideCurveProvider::ScopedAccess access(&guides);
    const auto target = library.currentLayerTarget(group);
    if (!matches(target)) {
        return {};
    }
    Snapshot result;
    result.target = target;
    const auto parameters = guides.parameters(target.layer);
    for (std::size_t index = 0; index < result.values.size(); ++index) {
        result.values[index] = displayValue(parameters, static_cast<Parameter>(index));
    }
    return result;
}

GuideCurveLevelState::Selection GuideCurveLevelState::selection() const {
    const juce::ScopedLock model(library.getLock());
    return juce::isPositiveAndBelow(group, library.getNumGroups())
            ? Selection { library.currentLayerTarget(group), library.getLayerGroup(group).size() } : Selection {};
}

GuideCurveLevelState::Target GuideCurveLevelState::selectionTarget(const Target& context, int index) const {
    return context.group == group ? library.layerTarget(context, index) : Target {};
}

bool GuideCurveLevelState::selectLayer(const Target& context, const Target& destination) {
    return context.group == group && library.setCurrentIndex(context, destination, true);
}

std::optional<double> GuideCurveLevelState::parameterValue(const Target& target, Parameter parameter) const {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const GuideCurveProvider::ScopedAccess access(&guides);
    return validParameter(parameter) && matches(target) && library.isCurrentLayerTarget(target)
            ? std::optional<double>(displayValue(guides.parameters(target.layer), parameter)) : std::nullopt;
}

GuideCurveLevelState::Change GuideCurveLevelState::setParameter(const Target& target, Parameter parameter, double value) {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const GuideCurveProvider::ScopedAccess access(&guides);
    if (!std::isfinite(value) || value < 0.0 || value > 1.0 || !validParameter(parameter)
            || !matches(target) || !library.isCurrentLayerTarget(target)) {
        return {};
    }
    auto parameters = guides.parameters(target.layer);
    auto& level = parameters.*levels[static_cast<std::size_t>(parameter)];
    const float before = level;
    level = powf(static_cast<float>(value), 2.f);
    guides.setLevels(target.layer, parameters.noiseLevel, parameters.verticalOffsetLevel, parameters.phaseOffsetLevel);
    return { true, level != before };
}

bool GuideCurveLevelState::isCurrentTarget(const Target& target) const {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const GuideCurveProvider::ScopedAccess access(&guides);
    return matches(target) && library.isCurrentLayerTarget(target);
}
