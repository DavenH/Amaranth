#include <App/SingletonRepo.h>
#include <Audio/OscillatorLayerState.h>
#include <Audio/SynthAudioSource.h>

#include "SourceLayerMembership.h"
#include "CycleLayerGroups.h"

SourceLayerMembership::SourceLayerMembership(SingletonRepo& repo) :
        library (repo.get<MeshLibrary>("MeshLibrary"))
    ,   layers  (repo.get<OscillatorLayerState>("OscillatorLayerState"))
    ,   source  (repo.get<SynthAudioSource>("SynthAudioSource")) {
}

bool SourceLayerMembership::canMutate(const Target& context) const {
    return layers.isCurrentTarget(context) && library.canMutateLayers(context.group);
}

SourceLayerMembership::Result SourceLayerMembership::add(const Target& context, const Accepted& onAccepted) {
    return change(context, true, onAccepted);
}

SourceLayerMembership::Result SourceLayerMembership::remove(const Target& context, const Accepted& onAccepted) {
    return change(context, false, onAccepted);
}

SourceLayerMembership::Result SourceLayerMembership::change(const Target& context, bool adding, const Accepted& onAccepted) {
    const juce::ScopedLock audio(source.getLock());
    if (!canMutate(context)) {
        return {};
    }
    const Kind kind = adding ? Kind::Append
            : library.getLayerGroup(context.group).size() == 1 ? Kind::ResetLast : Kind::Erase;
    if (onAccepted) {
        onAccepted(kind, context);
    }
    if (!canMutate(context)) {
        return {};
    }
    if (adding) {
        if (!library.addLayer(context.group)) {
            return {};
        }
    } else {
        {
            const juce::ScopedLock model(library.getLock());
            library.getSelectedByType(context.group).clear();
        }
        // The original bool identifies reset-last, not mutation acceptance.
        library.removeLayerKeepingOne(context.group, context.layer);
    }
    if (context.group == LayerGroups::GroupTime) {
        source.prepareVoiceRasterizersAtSafeBoundary();
    }
    return { kind, context, library.currentLayerTarget(context.group), !library.isCurrentLayerTarget(context) };
}
