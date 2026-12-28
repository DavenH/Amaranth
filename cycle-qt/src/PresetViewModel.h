#pragma once

#include <memory>

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

#include "Waveform2DModel.h"
#include "domain/PresetSession.h"

namespace CycleQt {

class PresetViewModel :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QStringList layerNames READ layerNames NOTIFY documentChanged)
    Q_PROPERTY(int selectedLayer READ selectedLayer WRITE setSelectedLayer NOTIFY selectionChanged)
    Q_PROPERTY(double time READ time WRITE setTime NOTIFY morphChanged)
    Q_PROPERTY(double red READ red WRITE setRed NOTIFY morphChanged)
    Q_PROPERTY(double blue READ blue WRITE setBlue NOTIFY morphChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(int vertexCount READ vertexCount NOTIFY stateChanged)
    Q_PROPERTY(int cubeCount READ cubeCount NOTIFY stateChanged)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY waveformChanged)
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(int selectedVertex READ selectedVertex WRITE setSelectedVertex NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedVertexValues READ selectedVertexValues NOTIFY editStateChanged)
    Q_PROPERTY(float amplitude READ amplitude NOTIFY editStateChanged)
    Q_PROPERTY(bool editable READ editable NOTIFY stateChanged)
    Q_PROPERTY(bool editing READ isEditing NOTIFY editStateChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY editStateChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY editStateChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY editStateChanged)
    Q_PROPERTY(QString undoDescription READ undoDescription NOTIFY editStateChanged)
    Q_PROPERTY(QString redoDescription READ redoDescription NOTIFY editStateChanged)
    Q_PROPERTY(bool canEraseSelected READ canEraseSelected NOTIFY selectedCommandAvailabilityChanged)

public:
    // The control-thread session and shared graphical model outlive their projections.
    PresetViewModel(PresetSession& session, Waveform2DModel& graphics, QObject* parent = nullptr);
    ~PresetViewModel() override;

    QString title() const;
    QString error() const;
    QStringList layerNames() const { return m_layerNames; }
    int selectedLayer() const;
    double time() const { return m_session.morph().time; }
    double red() const { return m_session.morph().red; }
    double blue() const { return m_session.morph().blue; }
    QString status() const;
    int vertexCount() const;
    int cubeCount() const;
    qulonglong revision() const { return m_graphics.source()->generation(); }
    NumericCurveSource* source() { return m_graphics.source(); }
    std::shared_ptr<const WaveformSnapshot> waveform() const { return m_graphics.waveform(); }
    int selectedVertex() const { return m_session.selectedVertex(); }
    QVariantMap selectedVertexValues() const;
    float amplitude() const { return m_session.selectedVertexValues().amplitude; }
    bool editable() const;
    bool isEditing() const { return m_session.isEditing(); }
    bool modified() const { return m_session.modified(); }
    bool canUndo() const { return m_session.canUndo(); }
    bool canRedo() const { return m_session.canRedo(); }
    QString undoDescription() const;
    QString redoDescription() const;
    bool canSelectedCommand(SelectedCommandKind kind) const { return m_session.canSelectedCommand(kind); }
    SelectedCommand captureSelectedCommand(SelectedCommandKind kind) const { return m_session.captureSelectedCommand(kind); }
    bool canEraseSelected() const { return canSelectedCommand(SelectedCommandKind::Erase); }
    EraseSelectedCommand captureEraseSelected() const { return captureSelectedCommand(SelectedCommandKind::Erase); }

    Q_INVOKABLE bool open(const QUrl& file);
    Q_INVOKABLE bool beginAmplitudeEdit();
    Q_INVOKABLE bool updateAmplitude(float value);
    Q_INVOKABLE bool commitAmplitudeEdit();
    Q_INVOKABLE bool cancelAmplitudeEdit();
    Q_INVOKABLE bool applyAmplitude(float value);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    void setSelectedLayer(int index);
    void setSelectedVertex(int index);
    void setTime(double value);
    void setRed(double value);
    void setBlue(double value);

Q_SIGNALS:
    void documentChanged();
    void selectionChanged();
    void morphChanged();
    void stateChanged();
    void errorOccurred(const QString& message);
    void waveformChanged();
    void editStateChanged();
    void selectedCommandAvailabilityChanged();

private:
    void sessionChanged(unsigned changes) override;
    void errorReported(const std::string& message) override;
    void vertexInspectorChanged() override;
    void synchronizeLayerNames();

    QString m_inputError;
    QStringList m_layerNames;
    Waveform2DModel& m_graphics;
    PresetSession& m_session;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
