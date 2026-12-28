#include <utility>

#include <QObject>

#include <Audio/Effects/EffectParameterState.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/EffectKnobPresentation.h>

#include "EffectPanelModel.h"
#include "domain/ParameterEdits.h"

namespace CycleQt {
namespace {
    EffectPanelModel::OwnerFacet directEffectOwner(EffectParameterState& owner, SynthAudioSource& source) {
        return {
            owner.parameterCount(),
            [&owner] {
                const auto state = owner.snapshot();
                QVariantList result;
                for (int index = 0; index < state.parameterCount(); ++index) {
                    result.append(state.parameterValue(index));
                }
                return result;
            },
            [&owner] { return owner.isEnabled(); },
            [&owner, &source](int index) {
                const juce::ScopedLock command(source.getLock());
                return owner.setParameter(index, owner.resetValue(index), true).targetChanged;
            },
            [&owner] { return owner.setEnabled(!owner.isEnabled()); }
        };
    }
}

EffectPanelModel::EffectPanelModel(OwnerFacet owner, PresetSession& session, ParameterEdits& edits,
                                 unsigned changeFlag, Presentation presentation, QObject* parent) :
        QObject        (parent)
    ,   m_changeFlag   (changeFlag)
    ,   m_presentation (std::move(presentation))
    ,   m_owner        (std::move(owner))
    ,   m_session      (session)
    ,   m_edits        (edits) {
    m_subscription = m_session.subscribe(*this);
}

EffectPanelModel::EffectPanelModel(EffectParameterState& owner, SynthAudioSource& source, PresetSession& session,
                                 ParameterEdits& edits, unsigned changeFlag, Presentation presentation, QObject* parent) :
        EffectPanelModel(directEffectOwner(owner, source), session, edits, changeFlag, std::move(presentation), parent) {
}

EffectPanelModel::~EffectPanelModel() = default;

QVariantList EffectPanelModel::values() const {
    return m_owner.values();
}

bool EffectPanelModel::effectEnabled() const {
    return m_owner.isEnabled();
}

bool EffectPanelModel::editing() const {
    return m_edits.active();
}

bool EffectPanelModel::beginEdit(int index) {
    return m_edits.begin(index);
}

bool EffectPanelModel::updateValue(double value) {
    return m_edits.update(value);
}

bool EffectPanelModel::commitEdit() {
    return m_edits.commit();
}

bool EffectPanelModel::cancelEdit() {
    return m_edits.cancel();
}

bool EffectPanelModel::setValue(int index, double value) {
    return m_edits.setValue(index, value);
}

void EffectPanelModel::resetParameter(int index) {
    if (m_session.isEditing() || !isValidIndex(index)) {
        return;
    }
    // The original middle-button reset is a direct command, not a slider gesture.
    if (m_owner.resetParameter(index)) {
        m_session.markModified(m_changeFlag);
    }
}

void EffectPanelModel::toggleEnabled() {
    if (m_owner.toggleEnabled()) {
        m_session.markModified(m_changeFlag);
    }
}

QStringList EffectPanelModel::captions(int width) const {
    QStringList result;
    for (int index = 0; index < m_owner.parameterCount; ++index) {
        result.append(QString::fromStdString(m_presentation(index, width).caption.toStdString()));
    }
    return result;
}

QString EffectPanelModel::displayText(int index, double value) const {
    if (!isValidIndex(index)) {
        return {};
    }
    return QString::fromStdString(m_presentation(index, 0).displayText(value).toStdString());
}

QString EffectPanelModel::consoleText(int index, double value) const {
    if (!isValidIndex(index)) {
        return {};
    }
    return QString::fromStdString(m_presentation(index, 0).consoleText(value).toStdString());
}

QString EffectPanelModel::describe(int index, double value) const {
    if (!isValidIndex(index)) {
        return {};
    }
    return QString::fromStdString(m_presentation(index, 0).description(value).toStdString());
}

bool EffectPanelModel::isValidIndex(int index) const {
    return index >= 0 && index < m_owner.parameterCount;
}

void EffectPanelModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | m_changeFlag)) != 0) {
        Q_EMIT valuesChanged();
    }
}

}
