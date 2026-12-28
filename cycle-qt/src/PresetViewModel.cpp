#include <QPointer>

#include "PresetViewModel.h"

namespace CycleQt {

PresetViewModel::PresetViewModel(PresetSession& session, Waveform2DModel& graphics, QObject* parent) :
        QObject    (parent)
    ,   m_graphics (graphics)
    ,   m_session  (session) {
    setObjectName(QStringLiteral("presetViewModel"));
    synchronizeLayerNames();
    connect(graphics.source(), &NumericCurveSource::changed, this, &PresetViewModel::waveformChanged);
    connect(&graphics, &Waveform2DModel::changed, this, &PresetViewModel::stateChanged);
    connect(&graphics, &Waveform2DModel::errorOccurred, this, &PresetViewModel::errorOccurred);
    m_subscription = m_session.subscribe(*this);
}

PresetViewModel::~PresetViewModel() = default;

QString PresetViewModel::title() const {
    return QString::fromStdString(m_session.title());
}

QString PresetViewModel::undoDescription() const {
    return QString::fromStdString(m_session.undoDescription());
}

QString PresetViewModel::redoDescription() const {
    return QString::fromStdString(m_session.redoDescription());
}

QString PresetViewModel::error() const {
    if (!m_inputError.isEmpty()) {
        return m_inputError;
    }
    const auto error = QString::fromStdString(m_session.error());
    return error.isEmpty() ? m_graphics.error() : error;
}

int PresetViewModel::selectedLayer() const {
    return m_session.selectedLayer();
}

QString PresetViewModel::status() const {
    switch (m_graphics.status()) {
        case TimeGraphicSource::Status::Ready:             return QStringLiteral("ready");
        case TimeGraphicSource::Status::GuidesUnavailable: return QStringLiteral("guides-unavailable");
        default:                                          return QStringLiteral("empty");
    }
}

int PresetViewModel::vertexCount() const {
    return m_session.vertexCount();
}

int PresetViewModel::cubeCount() const {
    return m_session.cubeCount();
}

bool PresetViewModel::open(const QUrl& file) {
    if (!file.isLocalFile()) {
        const QString message = tr("Choose a local Cycle preset file.");
        m_inputError = message;
        const QPointer<PresetViewModel> alive(this);
        Q_EMIT stateChanged();
        if (alive) {
            Q_EMIT errorOccurred(message);
        }
        return false;
    }

    m_inputError.clear();
    return m_session.open(file.toLocalFile().toStdString());
}

QVariantMap PresetViewModel::selectedVertexValues() const {
    const auto values = m_session.selectedVertexValues();
    return {
        { QStringLiteral("time"), values.time },
        { QStringLiteral("red"), values.red },
        { QStringLiteral("blue"), values.blue },
        { QStringLiteral("phase"), values.phase },
        { QStringLiteral("amplitude"), values.amplitude }
    };
}

bool PresetViewModel::editable() const {
    return m_session.canEditAmplitude();
}

void PresetViewModel::setSelectedLayer(int index) {
    m_session.selectLayer(index);
}

void PresetViewModel::setSelectedVertex(int index) {
    m_session.selectVertex(index);
}

bool PresetViewModel::beginAmplitudeEdit() {
    return m_session.beginAmplitudeEdit();
}

bool PresetViewModel::updateAmplitude(float value) {
    return m_session.updateAmplitude(value);
}

bool PresetViewModel::commitAmplitudeEdit() {
    return m_session.commitAmplitudeEdit();
}

bool PresetViewModel::cancelAmplitudeEdit() {
    return m_session.cancelAmplitudeEdit();
}

bool PresetViewModel::applyAmplitude(float value) {
    // A signal consumer may delete this projection while the session completes the command.
    PresetSession& session = m_session;
    if (!session.beginAmplitudeEdit()) {
        return false;
    }

    const bool changed = session.updateAmplitude(value);
    session.commitAmplitudeEdit();
    return changed;
}

bool PresetViewModel::undo() {
    return m_session.undo();
}

bool PresetViewModel::redo() {
    return m_session.redo();
}

void PresetViewModel::setTime(double value) {
    m_session.setTime(value);
}

void PresetViewModel::setRed(double value) {
    m_session.setRed(value);
}

void PresetViewModel::setBlue(double value) {
    m_session.setBlue(value);
}

void PresetViewModel::synchronizeLayerNames() {
    m_layerNames.clear();
    for (const auto& name : m_session.layerNames()) {
        m_layerNames.append(QString::fromStdString(name));
    }
}

void PresetViewModel::sessionChanged(unsigned changes) {
    const QPointer<PresetViewModel> alive(this);
    if ((changes & PresetSession::DocumentChanged) != 0) {
        synchronizeLayerNames();
    }
    if ((changes & PresetSession::StateChanged) != 0) {
        m_inputError.clear();
    }

    // QObject consumers can retire this projection or a peer during any signal.
    if ((changes & PresetSession::DocumentChanged) != 0) {
        Q_EMIT documentChanged();
    }
    if (alive && (changes & PresetSession::SelectionChanged) != 0) {
        Q_EMIT selectionChanged();
    }
    if (alive && (changes & PresetSession::MorphChanged) != 0) {
        Q_EMIT morphChanged();
    }
    if (alive && (changes & PresetSession::EditStateChanged) != 0) {
        Q_EMIT editStateChanged();
    }
    if (alive && (changes & PresetSession::StateChanged) != 0) {
        Q_EMIT stateChanged();
    }
}

void PresetViewModel::errorReported(const std::string& message) {
    Q_EMIT errorOccurred(QString::fromStdString(message));
}

void PresetViewModel::vertexInspectorChanged() {
    Q_EMIT selectedCommandAvailabilityChanged();
}

}
