#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>
#include <App/GraphicProductsSource.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.h>

#include "GraphicCompletion.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

// One borrowing graphic-product coordinator per instrument. Projections
// share owning numeric columns and cached ramps, never duplicate DSP preparation.
class GraphicProductsModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(int preparationWidth READ preparationWidth WRITE setPreparationWidth NOTIFY changed)
    Q_PROPERTY(int status READ status NOTIFY changed)
    Q_PROPERTY(qulonglong generation READ generation NOTIFY changed)

public:
    using DisplayProgressReader = std::function<std::optional<float>()>;

    GraphicProductsModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~GraphicProductsModel() override;

    int preparationWidth() const { return m_width; }
    int status() const { return static_cast<int>(m_publication.status); }
    qulonglong generation() const { return m_generation; }
    qulonglong envelopePreparationRevision(int group) const;
    qulonglong guideEnvelopePreparationRevision(int group) const;
    qulonglong scratchPreparationRevision() const;
    qulonglong authoredInputPreparationRevision() const;
    CycleMorphDocument::Snapshot morph() const { return m_observedMorph; }
    std::shared_ptr<const GraphicProductsSource::Columns> columns() const { return m_publication.columns; }
    std::shared_ptr<const GraphicProductsSource::TimeColumns> timeColumns() const { return m_publication.timeColumns; }

    // Raw canonical facts, cached on owner publication. Shared presentation/material
    // policy decides grid visibility and validates the saved style index, not this provider.
    int activeTimeLayers() const { return m_activeTimeLayers; }
    int timeSurfaceStyle() const { return m_timeSurfaceStyle; }

    // GUI-thread live display fact. No canonical preparation or publication.
    bool timeDetailReduced() const;

    // GUI/control-thread borrow. All participating keys and the current key are cached
    // before publication; navigation never queries the engine or guide provider.
    const std::vector<float>& harmonicRamp(int key) const;
    void setPreparationWidth(int width);
    // Opt-in control-thread observation; no scheduling, publication or callbacks.
    void setPreparationObservation(const GraphicPreparationObservation::Handle& observation) { m_observation = observation; }

    // Accepted transport positions also publish when the coordinate is unchanged
    // (Rewind/End). Reuse the existing captured playback and settlement round.
    void requestPlaybackPosition();

    // One GUI/control-thread transport owner. The reader is a quiet O(1) borrow;
    // it neither publishes nor prepares, and absence never selects a fallback column.
    void setDisplayProgressSource(QObject& owner, DisplayProgressReader reader);
    void clearDisplayProgressSource(QObject& owner);

    // Complete selected authored products on this existing queue before any
    // external publication. Participants retire their subscription at destructor entry.
    std::unique_ptr<GraphicCompletion::Subscription> subscribeAuthored(
            QObject& owner, GraphicCompletion::Callback prepare, GraphicCompletion::Callback publish,
            GraphicCompletion::Phase phase = GraphicCompletion::Phase::Source);
    void requestAuthoredRefresh();
    bool isCurrentRound(const GraphicCompletion::Round& round) const;
    // Owning facts after every Source/Decoration preparation has completed.
    // This does not certify input readiness; callers separately require isSettled().
    GraphicCompletion::Round completedPublication() const;

    // GUI/control thread only. False until every queued/current preparation and
    // position publication round has finished, including its synchronous observers.
    // The resize debounce is excluded: its retained products remain usable until
    // the timer queues preparation. Settlement does not imply a Ready status.
    bool isSettled() const;

Q_SIGNALS:
    void columnsChanged();
    void timeColumnsChanged();
    void timeSurfaceStateChanged();
    void positionChanged();
    // Captured primary-position seeds are installed. Raw producers must update
    // even for unchanged Rewind/End, preserving their queued stronger intents.
    void playbackPositionPublished();
    // Original morph release refresh, including an unchanged final coordinate.
    void morphRefreshPublished();
    void changed();
    // Emitted after publication only if no successor work remains. An observer may
    // enqueue a new round; consumers must recheck isSettled() when draining work.
    void preparationSettled();
    void errorOccurred(const QString& message);

private:
    using Refresh = GraphicProductsSource::Refresh;

    struct PendingNotifications {
        bool columns {};
        bool timeColumns {};
        bool timeState {};
        bool playback {};
        bool position {};
        bool morphRefresh {};
    };

    void sessionChanged(unsigned changes) override;
    void morphGestureChanged() override;
    void processingStageChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void layerAdded(int group, int index, MeshLibrary::ChangeCause cause) override;
    void layerRemoved(int group, int index, MeshLibrary::ChangeCause cause) override;
    void ownerChanged(int group, MeshLibrary::ChangeCause cause = MeshLibrary::ChangeCause::Content);
    void queueLayerEdit(int group, OscillatorLayerState::Edit edit);
    void queueRefresh(Refresh kind);
    void queueEnvelope(int group);
    void queueGuide(int channel = -1);
    GraphicPreparationObservation::Handle preparationObservation() const;
    void scheduleRefresh();
    void resetDisplayProgressSource();
    void refresh();
    void publishCompleted(const GraphicCompletion::Delivery& delivery);
    CompletedGraphicRound completedRound(bool columns, bool timeColumns, bool position,
                                        bool playback, bool morphRefresh) const;
    bool applyMorphDetail();
    void restoreMorphDetail();
    void cacheLogRegion(int key);
    void cacheColumnKeys(const GraphicProductsSource::NumericColumns* columns);
    void cachePublication();
    bool refreshTimeSurfaceState();
    void reportUnavailable();
    bool morphNeedsPreparation(const CycleMorphDocument::Snapshot& next) const;

    int m_width {};
    int m_activeTimeLayers {};
    int m_timeSurfaceStyle {};
    bool m_refreshQueued {};
    bool m_positionPending {};
    bool m_timeLayersDirty { true };
    bool m_morphDetailApplied {};
    bool m_morphRefreshPending {};
    bool m_retiring {};
    unsigned m_refreshDepth {};
    GraphicProductsSource::Request m_pending;
    PendingNotifications m_notifications;
    std::optional<Cycle::Rasterization::GraphicPlaybackPreparation::Captured> m_pendingPlayback;
    qulonglong m_generation {};
    qulonglong m_rampCopies {};
    qulonglong m_timeLayerVisits {};
    std::uint64_t m_unisonRevision {};
    CycleMorphDocument::Snapshot m_observedMorph;
    GraphicPreparationObservation::Handle m_observation;
    GraphicCompletion m_completion;
    QPointer<QObject> m_displayProgressOwner;
    DisplayProgressReader m_displayProgressReader;
    QMetaObject::Connection m_displayProgressRetirement;
    std::shared_ptr<GraphicProductsSource> m_graphics;
    GraphicProductsSource::Publication m_publication;
    std::map<int, std::vector<float>> m_logRegions;
    QTimer m_resizeTimer;
    CycleEngineBootstrap& m_engine;
    PresetSession& m_session;
    Settings& m_settings;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
