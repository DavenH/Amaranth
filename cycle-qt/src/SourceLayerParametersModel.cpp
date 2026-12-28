#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/OscillatorLayerParameterPresentation.h>

#include "SourceLayerParametersModel.h"
#include "domain/SourceLayerParameterEdits.h"

namespace CycleQt {

SourceLayerParametersModel::SourceLayerParametersModel(CycleEngineBootstrap& engine, PresetSession& session,
                                                     Domain domain, QObject* parent) :
        QObject    (parent)
    ,   m_spectral (domain == Domain::Spectrum)
    ,   m_session  (session)
    ,   m_edits    (session.sourceLayerParameters(m_spectral)) {
    setObjectName(m_spectral ? QStringLiteral("spectrumLayerParametersModel") : QStringLiteral("timeLayerParametersModel"));
    m_state = m_edits.snapshot();
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

SourceLayerParametersModel::~SourceLayerParametersModel() = default;

QVariantList SourceLayerParametersModel::values() const {
    if (!valid()) {
        return {};
    }
    return m_spectral ? QVariantList { m_state.pan, m_state.range } : QVariantList { m_state.pan };
}

QStringList SourceLayerParametersModel::captions() const {
    namespace Presentation = OscillatorLayerParameterPresentation;
    QStringList result { QString::fromStdString(Presentation::pan().label.toStdString()) };
    if (m_spectral) {
        result.append(QString::fromStdString(Presentation::range(magnitude()).label.toStdString()));
    }
    return result;
}

bool SourceLayerParametersModel::editing() const { return m_edits.active(); }
bool SourceLayerParametersModel::magnitude() const { return m_state.target.group == LayerGroups::GroupSpect; }

bool SourceLayerParametersModel::beginEdit(int index) {
    return !m_session.isEditing() && m_edits.begin(index);
}

bool SourceLayerParametersModel::updateValue(double value) { return m_edits.update(value); }
bool SourceLayerParametersModel::commitEdit() { return m_edits.commit(); }
bool SourceLayerParametersModel::cancelEdit() { return m_edits.cancel(); }

bool SourceLayerParametersModel::setValue(int index, double value) {
    return !m_session.isEditing() && m_edits.setValue(index, value);
}

QString SourceLayerParametersModel::describe(int index, double value) const {
    namespace Presentation = OscillatorLayerParameterPresentation;
    if (index < 0 || index > (m_spectral ? 1 : 0)) {
        return {};
    }
    auto spec = index == 0 ? Presentation::pan() : Presentation::range(magnitude());
    return QString::fromStdString((spec.console.toString(value) + " - " + spec.help).toStdString());
}

void SourceLayerParametersModel::refresh() {
    m_state = m_edits.snapshot();
    Q_EMIT valuesChanged();
}

void SourceLayerParametersModel::queueRefresh() {
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refresh();
    }, Qt::QueuedConnection);
}

void SourceLayerParametersModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::SpectrumDomainChanged | PresetSession::EditStateChanged
            | PresetSession::TimeLayerParameterChanged | PresetSession::MagnitudeLayerParameterChanged
            | PresetSession::PhaseLayerParameterChanged)) != 0) {
        refresh();
    }
}

void SourceLayerParametersModel::layerChanged(int, int) { queueRefresh(); }
void SourceLayerParametersModel::layerAdded(int, int) { queueRefresh(); }
void SourceLayerParametersModel::layerRemoved(int, int) { queueRefresh(); }
void SourceLayerParametersModel::effectiveMeshChanged(int, Mesh*) { queueRefresh(); }

}
