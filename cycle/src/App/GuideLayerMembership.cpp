#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveMesh.h>

#include "GuideLayerMembership.h"
#include "GuideCurveGraphicSource.h"
#include "CycleLayerGroups.h"

namespace {
    constexpr int group = LayerGroups::GroupGuideCurve;
}

GuideLayerMembership::GuideLayerMembership(SingletonRepo& repo, GuideCurveGraphicSource& graphic) :
        library (repo.get<MeshLibrary>("MeshLibrary"))
    ,   guides  (repo.get<GuideCurveRuntime>("GuideCurveRuntime"))
    ,   source  (repo.get<SynthAudioSource>("SynthAudioSource"))
    ,   graphic (graphic) {
}

bool GuideLayerMembership::canMutate(const Target& context) const {
    return context.group == group && library.isCurrentLayerTarget(context) && library.canMutateLayers(group);
}

GuideLayerMembership::Result GuideLayerMembership::add(
        const Target& context, const Accepted& onAccepted, const Prepared& onPrepared) {
    return change(context, true, onAccepted, onPrepared);
}

GuideLayerMembership::Result GuideLayerMembership::remove(
        const Target& context, const Accepted& onAccepted, const Prepared& onPrepared) {
    return change(context, false, onAccepted, onPrepared);
}

GuideLayerMembership::Result GuideLayerMembership::change(
        Target context, bool adding, const Accepted& onAccepted, const Prepared& onPrepared) {
    const juce::ScopedLock audio(source.getLock());
    if (!canMutate(context)) {
        return {};
    }
    const Kind kind = adding ? Kind::Append : library.getLayerGroup(group).size() == 1 ? Kind::ResetLast : Kind::Erase;
    if ((onAccepted && !onAccepted(kind, context)) || !canMutate(context)) {
        return {};
    }
    Result result;
    const auto prepared = [&](const MeshLibrary::LayerMutation& mutation) {
        const Kind resultKind = adding ? Kind::Append : mutation.resetLast ? Kind::ResetLast : Kind::Erase;
        result = prepare(context, resultKind, mutation);
        if (onPrepared) {
            onPrepared(result);
        }
    };
    if (adding) {
        library.addLayer(context, prepared);
    } else {
        {
            const juce::ScopedLock model(library.getLock());
            library.getSelectedByType(group).clear();
        }
        guides.removeParametersForLayer(context.layer);
        library.removeLayerKeepingOne(context, prepared);
    }
    return result;
}

GuideLayerMembership::Result GuideLayerMembership::prepare(
        const Target& context, Kind kind, const MeshLibrary::LayerMutation& mutation) {
    bool globalRefresh {};
    if (kind == Kind::Append) {
        GuideCurveMesh::initialiseIfNeeded(library.getMesh(group, mutation.affected.layer));
        guides.ensureGuideCount();
    } else {
        globalRefresh = library.layerRemoved(group, context.layer) || context.layer == 0;
        library.rebuildLayerDependencies(group);
    }
    graphic.prepareAllTables();
    const bool changed = mutation.current.slot != context.slot || mutation.current.layer != context.layer;
    return { kind, context, mutation.current, changed, globalRefresh };
}
