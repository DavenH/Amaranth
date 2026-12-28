#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>

#include "AudioMenuModel.h"

namespace CycleQt {
namespace {

namespace Presentation = AudioMenuPresentation;

const char* objectName(Presentation::Action action) {
    switch (action) {
        case Presentation::Action::PitchBendRange:    return "pitchBendRangeMenu";
        case Presentation::Action::ModulationMatrix: return "openModulationMatrix";
        case Presentation::Action::Declick:          return "declickAudioAction";
        case Presentation::Action::BendRange2:       return "pitchBend2AudioAction";
        case Presentation::Action::BendRange6:       return "pitchBend6AudioAction";
        case Presentation::Action::BendRange12:      return "pitchBend12AudioAction";
    }
    return "";
}

QVariantMap commandRow(Presentation::Action action) {
    const auto& command = Presentation::command(action);
    return { { "action", static_cast<int>(action) }, { "text", QString::fromUtf8(command.label) },
             { "objectName", QString::fromUtf8(objectName(action)) },
             { "submenu", action == Presentation::Action::PitchBendRange } };
}

QVariantList originalRows() {
    QVariantList result;
    for (const auto action : Presentation::rows()) {
        result.append(action ? commandRow(*action) : QVariantMap { { "action", -1 } });
    }
    return result;
}

QVariantList originalRanges() {
    QVariantList result;
    for (const auto action : Presentation::ranges()) {
        result.append(commandRow(action));
    }
    return result;
}

}

AudioMenuModel::AudioMenuModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject        (parent)
    ,   m_rows         (originalRows())
    ,   m_rangeRows    (originalRanges())
    ,   m_options      (engine.repository())
    ,   m_session      (session)
    ,   m_subscription (session.subscribe(*this)) {
    refresh();
}

AudioMenuModel::~AudioMenuModel() = default;

bool AudioMenuModel::declick() const {
    return Presentation::checked(Presentation::Action::Declick, m_facts);
}

bool AudioMenuModel::openingValid() const {
    return m_openingContext && m_session.isCurrentFileContext(*m_openingContext);
}

void AudioMenuModel::captureOpening() {
    m_openingContext = m_session.captureFileContext();
    refresh();
}

void AudioMenuModel::refresh() {
    const auto facts = m_options.facts();
    const bool factsChanged = facts.declick != m_facts.declick || facts.pitchBendRange != m_facts.pitchBendRange
            || m_checkedActions.isEmpty();
    const bool valid = openingValid();
    const bool validityChanged = std::exchange(m_publishedOpeningValid, valid) != valid;
    if (factsChanged) {
        m_facts = facts;
        QVariantMap checked;
        for (const auto& command : Presentation::commands()) {
            const auto key = QString::number(static_cast<int>(command.action));
            checked.insert(key, Presentation::checked(command.action, facts));
        }
        m_checkedActions = std::move(checked);
    }
    const QPointer<AudioMenuModel> alive(this);
    if (factsChanged) {
        Q_EMIT checkedActionsChanged();
    }
    if (alive && validityChanged) {
        Q_EMIT openingValidChanged();
    }
}

void AudioMenuModel::sessionChanged(unsigned) { refresh(); }

bool AudioMenuModel::trigger(int value) {
    const auto* descriptor = Presentation::commandForMenuId(value);
    const auto context = m_openingContext;
    if (descriptor == nullptr || descriptor->action == Presentation::Action::PitchBendRange || !context
            || !m_session.isCurrentFileContext(*context)) {
        return false;
    }
    const auto command = *descriptor;
    if (command.action == Presentation::Action::ModulationMatrix) {
        Q_EMIT modulationRequested();
        return true;
    }
    const bool changed = command.action == Presentation::Action::Declick
            ? m_options.toggleDeclick() : m_options.setPitchBendRange(command.bendRange);
    if (changed) {
        m_session.markModified();
    }
    // Publication can destroy this projection or load another preset. A valid
    // repeated range is handled without any persistent change or publication.
    return true;
}

}
