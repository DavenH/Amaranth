#include <optional>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>

#include "OscillatorLayerControlsModel.h"
#include "LayerTargetValues.h"

namespace CycleQt {
namespace {
    QVariantMap identityValues(std::uint64_t generation, std::uint64_t slot) {
        // Decimal strings retain opaque 64-bit identities through QML.
        return { { "generation", QString::number(qulonglong(generation)) },
                 { "slot", QString::number(qulonglong(slot)) } };
    }

    std::optional<OscillatorLayerState::ScratchTarget> readScratchTarget(const QVariantMap& values) {
        for (const auto* key : { "generation", "slot", "channel" }) {
            if (!values.contains(QString::fromUtf8(key))) {
                return std::nullopt;
            }
        }
        bool generationValid;
        bool slotValid;
        bool channelValid;
        OscillatorLayerState::ScratchTarget target;
        target.generation = values.value("generation").toULongLong(&generationValid);
        target.slot = values.value("slot").toULongLong(&slotValid);
        target.channel = values.value("channel").toInt(&channelValid);
        return generationValid && slotValid && channelValid
                ? std::optional<OscillatorLayerState::ScratchTarget>(target) : std::nullopt;
    }

    bool sameSnapshot(const OscillatorLayerState::Snapshot& first, const OscillatorLayerState::Snapshot& second) {
        return first.target.generation == second.target.generation && first.target.slot == second.target.slot
                && first.target.group == second.target.group && first.target.layer == second.target.layer
                && first.active == second.active && first.mode == second.mode
                && first.modeApplicable == second.modeApplicable && first.scratchChannel == second.scratchChannel
                && first.speedApplicable == second.speedApplicable;
    }
}

OscillatorLayerControlsModel::OscillatorLayerControlsModel(CycleEngineBootstrap& engine, PresetSession& session,
                                                         Domain domain, QObject* parent) :
        QObject      (parent)
    ,   m_domain     (domain)
    ,   m_spectrum   (engine.repository())
    ,   m_membership (engine.repository())
    ,   m_layers     (engine.repository().get<OscillatorLayerState>("OscillatorLayerState"))
    ,   m_session    (session) {
    setObjectName(domain == Domain::Time ? QStringLiteral("timeLayerControlsModel")
            : QStringLiteral("spectrumLayerControlsModel"));
    m_state = m_layers.snapshot(currentGroup());
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

OscillatorLayerControlsModel::~OscillatorLayerControlsModel() = default;

int OscillatorLayerControlsModel::currentGroup() const {
    return m_domain == Domain::Time ? LayerGroups::GroupTime : m_spectrum.currentGroup();
}

QVariantMap OscillatorLayerControlsModel::captureTarget() const {
    if (!m_state.valid()) {
        return {};
    }
    return LayerTargetValues::encode(m_state.target);
}

bool OscillatorLayerControlsModel::apply(const QVariantMap& values, OscillatorLayerState::Edit edit, int value) {
    const auto target = LayerTargetValues::decode(values);
    if (!target.has_value() || target->group != currentGroup()) {
        return false;
    }
    return m_session.setOscillatorLayer(*target, edit, value);
}

bool OscillatorLayerControlsModel::setActive(const QVariantMap& target, bool active) {
    return apply(target, OscillatorLayerState::Edit::Active, active ? 1 : 0);
}

bool OscillatorLayerControlsModel::setMode(const QVariantMap& target, int mode) {
    return apply(target, OscillatorLayerState::Edit::Mode, mode);
}

bool OscillatorLayerControlsModel::commandMode(int mode) {
    return m_session.commandOscillatorMode(m_layers.selection(currentGroup()).source, mode);
}

QVariantMap OscillatorLayerControlsModel::captureScratchMenu() const {
    const auto source = captureTarget();
    if (source.isEmpty()) {
        return {};
    }
    QVariantList choices;
    for (const auto& choice : m_layers.scratchChoices()) {
        auto target = identityValues(choice.target.generation, choice.target.slot);
        target.insert("channel", choice.target.channel);
        const auto text = choice.target.channel < 0 ? QString::fromUtf8("\xe2\x80\x93")
                : QString::number(choice.target.channel + 1);
        choices.push_back(QVariantMap { { "target", target }, { "text", text } });
    }
    return { { "source", source }, { "choices", choices } };
}

bool OscillatorLayerControlsModel::setScratch(const QVariantMap& source, const QVariantMap& destination) {
    const auto sourceTarget = LayerTargetValues::decode(source);
    const auto scratchTarget = readScratchTarget(destination);
    if (!sourceTarget.has_value() || !scratchTarget.has_value() || sourceTarget->group != currentGroup()) {
        return false;
    }
    return m_session.setOscillatorScratch(*sourceTarget, *scratchTarget);
}

bool OscillatorLayerControlsModel::changeMembership(const QVariantMap& values, bool adding) {
    const auto target = LayerTargetValues::decode(values);
    return target && target->group == currentGroup() && m_session.changeSourceLayerMembership(*target, adding);
}

bool OscillatorLayerControlsModel::addLayer(const QVariantMap& target) { return changeMembership(target, true); }
bool OscillatorLayerControlsModel::removeLayer(const QVariantMap& target) { return changeMembership(target, false); }

bool OscillatorLayerControlsModel::moveLayer(const QVariantMap& values, bool up) {
    const auto target = LayerTargetValues::decode(values);
    return m_domain == Domain::Spectrum && target && target->group == currentGroup()
            && m_session.moveSourceLayer(*target, up);
}

void OscillatorLayerControlsModel::refresh() {
    const auto state = m_layers.snapshot(currentGroup());
    if (!sameSnapshot(m_state, state)) {
        m_state = state;
        Q_EMIT changed();
    }
}

void OscillatorLayerControlsModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::SpectrumDomainChanged
            | PresetSession::TimeLayerActiveChanged | PresetSession::MagnitudeLayerActiveChanged
            | PresetSession::PhaseLayerActiveChanged | PresetSession::SpectralLayerModeChanged
            | PresetSession::ScratchRoutingChanged | PresetSession::EnvelopeChanged)) != 0) {
        refresh();
    }
}

void OscillatorLayerControlsModel::queueRefresh(int group) {
    if (group != currentGroup() || m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refresh();
    }, Qt::QueuedConnection);
}

void OscillatorLayerControlsModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.selectedBindingChanged) {
        queueRefresh(change.target.group);
    }
}

void OscillatorLayerControlsModel::layerChanged(int group, int) {
    queueRefresh(group);
}

void OscillatorLayerControlsModel::layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) {
    if (cause == MeshLibrary::ChangeCause::ScratchRoute) {
        queueRefresh(sourceGroup);
    } else {
        layerChanged(group, index);
    }
}

void OscillatorLayerControlsModel::layerAdded(int group, int) {
    structureChanged(group);
}

void OscillatorLayerControlsModel::layerRemoved(int group, int) {
    structureChanged(group);
}

void OscillatorLayerControlsModel::effectiveMeshChanged(int group, Mesh*) {
    structureChanged(group);
}

void OscillatorLayerControlsModel::structureChanged(int group) {
    if (group == LayerGroups::GroupScratch) {
        queueRefresh(currentGroup());
        Q_EMIT scratchChoicesInvalidated();
        return;
    }
    queueRefresh(group);
}

}
