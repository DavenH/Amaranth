#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>
#include <App/SpectrumGraphicSource.h>
#include <Audio/OscillatorLayerState.h>

#include "LayerSelectorModel.h"
#include "LayerTargetValues.h"
#include "EnvelopePanelModel.h"
#include "GuideCurveModel.h"

namespace CycleQt {
namespace {

LayerSelectorModel::OwnerFacet sourceOwner(CycleEngineBootstrap& engine, PresetSession& session,
                                         LayerSelectorModel::Domain domain) {
    auto& repo = engine.repository();
    auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
    const auto group = [&repo, domain] {
        return domain == LayerSelectorModel::Domain::Time ? LayerGroups::GroupTime : SpectrumGraphicSource(repo).currentGroup();
    };
    return {
        [&layers, group] {
            const auto selection = layers.selection(group());
            return LayerSelectorModel::State { selection.source, selection.count };
        },
        [&layers, group](const auto& context, int index) {
            return context.group == group() ? layers.selectionTarget(context, index) : MeshLibrary::LayerTarget {};
        },
        [&session, group](const auto& context, const auto& destination) {
            return context.group == group() && session.selectSourceLayer(context, destination);
        }
    };
}

LayerSelectorModel::OwnerFacet envelopeOwner(EnvelopePanelModel& envelopes) {
    const QPointer<EnvelopePanelModel> owner(&envelopes);
    return {
        [owner] { return owner ? LayerSelectorModel::State { owner->selectorContext(), owner->layerCount() }
                              : LayerSelectorModel::State {}; },
        [owner](const auto& context, int index) { return owner ? owner->selectorTarget(context, index) : MeshLibrary::LayerTarget {}; },
        [owner](const auto& context, const auto& destination) { return owner && owner->selectLayer(context, destination); }
    };
}

LayerSelectorModel::OwnerFacet guideOwner(GuideCurveModel& guides) {
    const QPointer<GuideCurveModel> owner(&guides);
    return {
        [owner] {
            const auto selection = owner ? owner->selection() : GuideCurveLevelState::Selection {};
            return LayerSelectorModel::State { selection.source, selection.count };
        },
        [owner](const auto& context, int index) {
            return owner ? owner->selectionTarget(context, index) : MeshLibrary::LayerTarget {};
        },
        [owner](const auto& context, const auto& destination) {
            return owner && owner->selectLayer(context, destination);
        }
    };
}

bool sameState(const LayerSelectorModel::State& first, const LayerSelectorModel::State& second) {
    return first.count == second.count && first.source.generation == second.source.generation
            && first.source.slot == second.source.slot && first.source.group == second.source.group
            && first.source.layer == second.source.layer;
}

}

LayerSelectorModel::LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session, Domain domain, QObject* parent) :
        LayerSelectorModel(engine, session, sourceOwner(engine, session, domain), parent) {
}

LayerSelectorModel::LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session,
                                     EnvelopePanelModel& envelopes, QObject* parent) :
        LayerSelectorModel(engine, session, envelopeOwner(envelopes), parent) {
    connect(&envelopes, &QObject::destroyed, this, [this] { refresh(true); });
}

LayerSelectorModel::LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session,
                                     GuideCurveModel& guides, QObject* parent) :
        LayerSelectorModel(engine, session, guideOwner(guides), parent) {
    connect(&guides, &QObject::destroyed, this, [this] { refresh(true); });
}

LayerSelectorModel::LayerSelectorModel(CycleEngineBootstrap& engine, PresetSession& session, OwnerFacet owner, QObject* parent) :
        QObject (parent)
    ,   m_owner (std::move(owner)) {
    m_state = m_owner.snapshot();
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

LayerSelectorModel::~LayerSelectorModel() = default;

QVariantMap LayerSelectorModel::captureContext() const {
    return LayerTargetValues::encode(m_state.source);
}

QVariantMap LayerSelectorModel::destinationTarget(const QVariantMap& values, int index) const {
    const auto context = LayerTargetValues::decode(values);
    return context ? LayerTargetValues::encode(m_owner.destination(*context, index)) : QVariantMap {};
}

bool LayerSelectorModel::select(const QVariantMap& sourceValues, const QVariantMap& destinationValues) {
    const auto source = LayerTargetValues::decode(sourceValues);
    const auto destination = LayerTargetValues::decode(destinationValues);
    const auto submit = m_owner.select;
    return source && destination && submit(*source, *destination);
}

QVariantMap LayerSelectorModel::captureMenu() const {
    const auto source = m_state.source;
    const auto encoded = LayerTargetValues::encode(source);
    if (encoded.isEmpty()) {
        return {};
    }
    QVariantList choices;
    choices.reserve(m_state.count);
    for (int index = 0; index < m_state.count; ++index) {
        const auto target = LayerTargetValues::encode(m_owner.destination(source, index));
        if (target.isEmpty()) {
            return {};
        }
        choices.push_back(QVariantMap { { "target", target }, { "index", index }, { "text", QString::number(index + 1) } });
    }
    return { { "source", encoded }, { "choices", choices } };
}

void LayerSelectorModel::refresh(bool forceInvalidation) {
    const auto state = m_owner.snapshot();
    if (!forceInvalidation && sameState(m_state, state)) {
        return;
    }
    m_state = state;
    const QPointer<LayerSelectorModel> alive(this);
    Q_EMIT contextInvalidated();
    if (alive) {
        Q_EMIT changed();
    }
}

void LayerSelectorModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        refresh(true);
    } else if ((changes & (PresetSession::SelectionChanged | PresetSession::SpectrumDomainChanged | PresetSession::EnvelopeChanged)) != 0) {
        refresh();
    }
}

void LayerSelectorModel::layerChanged(int group, int, MeshLibrary::ChangeCause cause, int) {
    if (cause != MeshLibrary::ChangeCause::ScratchRoute) {
        // Content may also replace/reorder destination slots while current stays.
        refresh(group == m_state.source.group);
    }
}

void LayerSelectorModel::membershipChanged(int group) {
    refresh(group == m_state.source.group);
}

void LayerSelectorModel::layerAdded(int group, int) { membershipChanged(group); }
void LayerSelectorModel::layerRemoved(int group, int) { membershipChanged(group); }
void LayerSelectorModel::effectiveMeshChanged(int, Mesh*) { refresh(); }

}
