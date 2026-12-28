#include <QColor>
#include <QPointer>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <App/UnisonEditorState.h>
#include <Audio/Effects/Unison.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/KnobPresentation.h>
#include <UI/Presentation/UnisonPresentation.h>
#include <Util/CycleEnums.h>

#include "UnisonPanelModel.h"

namespace CycleQt {
namespace {
    bool isValidIndex(int index) {
        return index >= 0 && index < Unison::numParams;
    }
}

UnisonPanelModel::UnisonPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject     (parent)
    ,   m_maxOrder  (engine.repository().get<AppConstants>("AppConstants").getAppConstant(Constants::MaxUnisonOrder))
    ,   m_maxDetune (engine.repository().get<AppConstants>("AppConstants").getAppConstant(Constants::MaxDetune))
    ,   m_owner     (engine.audioSource().getUnison())
    ,   m_source    (engine.audioSource())
    ,   m_session   (session)
    ,   m_editor    (session.unisonEditor()) {
    setObjectName(QStringLiteral("unisonPanelModel"));
    completeRestoredState();
    m_reportedGroup = groupMode();
    m_reportedEditing = editing();
    m_subscription = m_session.subscribe(*this);
}

UnisonPanelModel::~UnisonPanelModel() = default;

QVariantList UnisonPanelModel::values() const {
    const juce::ScopedLock command(m_source.getLock());
    QVariantList result;
    result.reserve(Unison::numParams);
    for (int index = 0; index < Unison::numParams; ++index) {
        result.append(m_editor.parameterValue(index));
    }
    return result;
}

bool UnisonPanelModel::groupMode() const {
    const juce::ScopedLock command(m_source.getLock());
    return m_editor.groupMode();
}

int UnisonPanelModel::selectedVoice() const {
    const juce::ScopedLock command(m_source.getLock());
    return m_editor.selectedVoice();
}

int UnisonPanelModel::voiceCount() const {
    const juce::ScopedLock command(m_source.getLock());
    return m_editor.voiceCount();
}

bool UnisonPanelModel::effectEnabled() const {
    return m_owner.isEnabled();
}

bool UnisonPanelModel::editing() const {
    const juce::ScopedLock command(m_source.getLock());
    return m_editor.editing();
}

QVariantList UnisonPanelModel::visibleParameters() const {
    QVariantList result;
    for (int index : UnisonPresentation::parameterIds(groupMode())) {
        result.append(index);
    }
    return result;
}

QVariantList UnisonPanelModel::knobColors() const {
    const bool group = groupMode();
    QVariantList result;
    for (int index : UnisonPresentation::parameterIds(group)) {
        const auto colour = index == Unison::Width ? UnisonPresentation::widthColour(group)
                                                  : KnobPresentation::defaultColour();
        result.append(QColor::fromRgba(colour.getARGB()));
    }
    return result;
}

bool UnisonPanelModel::beginEdit(int index) {
    if (m_session.isEditing()) {
        return false;
    }
    bool started;
    {
        const juce::ScopedLock command(m_source.getLock());
        started = !m_editor.editing() && m_editor.beginEdit(index);
    }
    m_session.unisonChanged(false);
    return started;
}

bool UnisonPanelModel::updateValue(double value) {
    return applyCommand([&] { (void) m_editor.updateEdit(value); });
}

bool UnisonPanelModel::commitEdit() {
    bool active;
    bool changed;
    {
        const juce::ScopedLock command(m_source.getLock());
        active = m_editor.editing();
        changed = m_editor.commitEdit();
    }
    m_session.unisonChanged(changed);
    return active;
}

bool UnisonPanelModel::cancelEdit() {
    bool active = false;
    applyCommand([&] {
        active = m_editor.editing();
        (void) m_editor.cancelEdit();
    });
    return active;
}

bool UnisonPanelModel::setValue(int index, double value) {
    if (m_session.isEditing() || editing()) {
        return false;
    }
    return applyCommand([&] {
        if (m_editor.beginEdit(index)) {
            (void) m_editor.updateEdit(value);
            (void) m_editor.commitEdit();
        }
    });
}

void UnisonPanelModel::resetParameter(int index) {
    if (isValidIndex(index)) {
        (void) setValue(index, Unison::resetValue(index));
    }
}

void UnisonPanelModel::toggleEnabled() {
    applyCommand([&] {
        (void) m_editor.commitEdit();
        (void) m_owner.setEnabled(!m_owner.isEnabled());
    });
}

bool UnisonPanelModel::setMode(bool group) {
    if (group == groupMode()) {
        return false;
    }
    return applyCommand([&] { m_editor.setMode(group); });
}

bool UnisonPanelModel::selectVoice(int index) {
    bool selected = false;
    applyCommand([&] { selected = m_editor.selectVoice(index); });
    return selected;
}

bool UnisonPanelModel::addVoice() {
    return applyCommand([&] { (void) m_editor.addVoice(); });
}

bool UnisonPanelModel::removeVoice() {
    return applyCommand([&] { (void) m_editor.removeVoice(); });
}

bool UnisonPanelModel::applyCommand(const std::function<void()>& command) {
    bool changed;
    {
        const juce::ScopedLock lock(m_source.getLock());
        const auto revision = m_owner.revision();
        command();
        changed = m_owner.revision() != revision;
        if (changed) {
            // The source lock excludes rendering while completing this owner's pending actions.
            m_owner.audioThreadUpdate();
        }
    }
    m_session.unisonChanged(changed);
    return changed;
}

QStringList UnisonPanelModel::captions(int width) const {
    QStringList result;
    for (int index : UnisonPresentation::parameterIds(groupMode())) {
        result.append(QString::fromStdString(presentation(index, width).caption.toStdString()));
    }
    return result;
}

EffectKnobPresentation::Spec UnisonPanelModel::presentation(int index, int width) const {
    return UnisonPresentation::knob(index, width, m_maxOrder, m_maxDetune);
}

QString UnisonPanelModel::displayText(int index, double value) const {
    if (!isValidIndex(index)) {
        return {};
    }
    return QString::fromStdString(presentation(index, 0).displayText(value).toStdString());
}

QString UnisonPanelModel::consoleText(int index, double value) const {
    if (!isValidIndex(index)) {
        return {};
    }
    return QString::fromStdString(presentation(index, 0).consoleText(value).toStdString());
}

QString UnisonPanelModel::describe(int index, double value) const {
    if (!isValidIndex(index)) {
        return {};
    }
    return QString::fromStdString(presentation(index, 0).description(value).toStdString());
}

void UnisonPanelModel::refreshProjection() {
    const bool group = groupMode();
    const bool active = editing();
    const bool mode = group != m_reportedGroup;
    const bool edit = active != m_reportedEditing;
    m_reportedGroup = group;
    m_reportedEditing = active;

    const QPointer<UnisonPanelModel> alive(this);
    if (mode) {
        Q_EMIT modeChanged();
    }
    if (alive) {
        Q_EMIT valuesChanged();
    }
    if (alive && edit) {
        Q_EMIT editingChanged();
    }
}

void UnisonPanelModel::completeRestoredState() {
    const juce::ScopedLock command(m_source.getLock());
    m_editor.reconcile();
    m_owner.audioThreadUpdate();
}

void UnisonPanelModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::UnisonChanged)) == 0) {
        return;
    }
    if ((changes & PresetSession::DocumentChanged) != 0) {
        completeRestoredState();
    }
    refreshProjection();
}

}
