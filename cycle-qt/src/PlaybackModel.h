#pragma once

#include <cstdint>
#include <memory>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>

#include <App/CycleMorphDocument.h>
#include <App/Doc/Document.h>

#include "domain/PresetSession.h"

Q_MOC_INCLUDE("WaveformViewportModel.h")

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;
class KeyboardPanelModel;
class WaveformViewportModel;

struct PlaybackSnapshot {
    float progress {};
    float depth { 1.f };
    double envelopePosition {};
    std::uint64_t positionRevision {};
    bool playing {};
    bool available {};
    bool mainTimer {};
    bool releaseTimer {};
};

// Toolkit clocks, deferred publication and viewport effects over CycleTransport.
// The engine and serialized session outlive this projection.
class PlaybackModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private CycleMorphDocument::Listener
    ,   private CycleMorphDocument::PublicationScheduler
    ,   private Document::Listener {
    Q_OBJECT
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(double depth READ depth NOTIFY changed)
    Q_PROPERTY(double envelopePosition READ envelopePosition NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY changed)
    Q_PROPERTY(bool mainTimerRunning READ mainTimerRunning NOTIFY changed)
    Q_PROPERTY(bool releaseTimerRunning READ releaseTimerRunning NOTIFY changed)
    Q_PROPERTY(qulonglong positionRevision READ positionRevision NOTIFY changed)
    Q_PROPERTY(CycleQt::WaveformViewportModel* waveformViewport READ waveformViewport WRITE setWaveformViewport NOTIFY viewportsChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* spectrumViewport READ spectrumViewport WRITE setSpectrumViewport NOTIFY viewportsChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* envelopeViewport READ envelopeViewport WRITE setEnvelopeViewport NOTIFY viewportsChanged)

public:
    PlaybackModel(CycleEngineBootstrap& engine, PresetSession& session, KeyboardPanelModel& keyboard,
                  GraphicProductsModel& products, QObject* parent = nullptr);
    ~PlaybackModel() override;

    std::shared_ptr<const PlaybackSnapshot> snapshot() const { return m_snapshot; }
    double progress() const { return m_snapshot->progress; }
    double depth() const { return m_snapshot->depth; }
    double envelopePosition() const { return m_snapshot->envelopePosition; }
    bool playing() const { return m_snapshot->playing; }
    bool available() const;
    bool mainTimerRunning() const { return m_snapshot->mainTimer; }
    bool releaseTimerRunning() const { return m_snapshot->releaseTimer; }
    qulonglong positionRevision() const { return m_snapshot->positionRevision; }
    std::uint64_t inputEpoch() const { return m_epoch; }
    QString unavailableReason() const;
    WaveformViewportModel* waveformViewport() const;
    WaveformViewportModel* spectrumViewport() const;
    WaveformViewportModel* envelopeViewport() const;
    void setWaveformViewport(WaveformViewportModel* viewport);
    void setSpectrumViewport(WaveformViewportModel* viewport);
    void setEnvelopeViewport(WaveformViewportModel* viewport);

    Q_INVOKABLE bool startPlayback();
    Q_INVOKABLE void stopPlayback();
    Q_INVOKABLE bool togglePlayback();
    Q_INVOKABLE void rewind();
    Q_INVOKABLE void toEnd();
    Q_INVOKABLE void setProgress(double position, bool updateMorphPanel = true);
    Q_INVOKABLE void zoomToAttack();
    Q_INVOKABLE void zoomToFull();
    void pointer(int localX, Qt::MouseButtons buttons);

Q_SIGNALS:
    void changed();
    void viewportsChanged();

private:
    class HostState;
    void sessionChanged(unsigned changes) override;
    void morphChanged(const CycleMorphDocument::Change& change) override;
    void post(CycleMorphDocument::Publication publication) override;
    void documentAboutToLoad() override;
    void documentHasLoaded() override;
    void publish();
    void queuePublish();
    void postPosition();
    void zoom(bool attack);
    void retire();

    bool m_loading {};
    bool m_publishQueued {};
    std::uint64_t m_epoch {};
    std::uint64_t m_positionRevision {};
    Settings& m_settings;
    MeshLibrary& m_library;
    Document& m_document;
    CycleMorphDocument& m_morph;
    CycleMorphDocument::Snapshot m_observedMorph;
    std::shared_ptr<HostState> m_host;
    std::shared_ptr<const PlaybackSnapshot> m_snapshot;
    QPointer<KeyboardPanelModel> m_keyboard;
    QPointer<GraphicProductsModel> m_products;
    QPointer<WaveformViewportModel> m_waveformViewport;
    QPointer<WaveformViewportModel> m_spectrumViewport;
    QPointer<WaveformViewportModel> m_envelopeViewport;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<CycleMorphDocument::Subscription> m_morphSubscription;
};

}
