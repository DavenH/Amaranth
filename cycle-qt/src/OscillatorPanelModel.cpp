#include <QRect>

#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/OscillatorPanelPresentation.h>

#include "OscillatorPanelModel.h"
#include "domain/ParameterEdits.h"
#include "domain/PresetSession.h"

namespace CycleQt {

OscillatorPanelModel::OscillatorPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject (parent)
    ,   m_owner (engine.repository().get<CycleOscillatorDocument>("CycleOscillatorDocument"))
    ,   m_edits (session.oscillatorEdits()) {
    setObjectName(QStringLiteral("oscillatorPanelModel"));
    m_subscription = m_owner.subscribe(*this);
    m_reportedEditing = editing();
    m_sessionSubscription = session.subscribe(*this);
}

OscillatorPanelModel::~OscillatorPanelModel() = default;

bool OscillatorPanelModel::editing() const { return m_edits.active(); }

QVariantList OscillatorPanelModel::values() const {
    const auto state = m_owner.snapshot();
    return { state.parameterValue(CycleOscillatorDocument::Volume),
             state.parameterValue(CycleOscillatorDocument::Octave),
             state.parameterValue(CycleOscillatorDocument::Speed) };
}

bool OscillatorPanelModel::beginEdit(int index) {
    return m_edits.begin(index);
}

bool OscillatorPanelModel::updateValue(double value) {
    return m_edits.update(value);
}

bool OscillatorPanelModel::commitEdit() {
    return m_edits.commit();
}

bool OscillatorPanelModel::cancelEdit() {
    return m_edits.cancel();
}

bool OscillatorPanelModel::setValue(int index, double value) {
    return m_edits.setValue(index, value);
}

QVariantList OscillatorPanelModel::layout(int width, int height) const {
    QVariantList result;
    for (const auto& bounds : OscillatorPanelPresentation::layout(width, height).sliders) {
        result.append(QVariant::fromValue(QRect(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight())));
    }
    return result;
}

QString OscillatorPanelModel::describe(int index, double value) const {
    return QString::fromStdString(OscillatorPanelPresentation::description(index, value).toStdString());
}

void OscillatorPanelModel::oscillatorChanged(unsigned touched, CycleOscillatorDocument::DisplayDelivery delivery) {
    juce::ignoreUnused(touched, delivery);
    Q_EMIT valuesChanged();
}

void OscillatorPanelModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::OscillatorChanged
            | PresetSession::EditStateChanged)) == 0) {
        return;
    }
    const bool active = editing();
    if (m_reportedEditing != active) {
        m_reportedEditing = active;
        Q_EMIT editingChanged();
    }
}

}
