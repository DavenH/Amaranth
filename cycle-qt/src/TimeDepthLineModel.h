#pragma once

#include <memory>

#include <QPointer>

#include <App/TimeDepthLineSource.h>

#include "DepthLineSource.h"
#include "GraphicCompletion.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;
class Waveform2DModel;

// Publication/settlement adapter over the existing raw and canonical producers.
// Domain preparation and dependency facts belong to TimeDepthLineSource.
class TimeDepthLineModel final :
        public DepthLineSource
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::DepthLineSource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY changed)

public:
    TimeDepthLineModel(CycleEngineBootstrap& engine, PresetSession& session, Waveform2DModel& raw,
                       GraphicProductsModel& products, QObject* parent = nullptr);
    ~TimeDepthLineModel() override;

    DepthLineSource* source() { return this; }
    std::shared_ptr<const DepthLinePresentation::Prepared> preparedDepthLines() const override { return m_publication.lines; }
    State presentationState() const override { return m_state; }
    bool valid() const { return m_state.visible; }
    qulonglong revision() const { return m_revision; }
    Q_INVOKABLE void refreshPresentationMetadata();

private:
    using Round = GraphicCompletion::Round;

    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void producersSettled();
    void queueRefresh(bool rebuild);
    void refresh();
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void prepare(qulonglong scratchRevision);
    void notify();
    void retire();
    bool updateState();

    bool m_pending { true };
    bool m_refreshQueued {};
    bool m_notificationPending {};
    int m_stage {};
    qulonglong m_revision {};
    qulonglong m_rawRevision {};
    qulonglong m_scratchRevision {};
    TimeDepthLineSource m_depth;
    TimeDepthLineSource::Publication m_publication;
    Round m_notice;
    State m_state { false, 1, 1.f };
    MeshLibrary& m_library;
    Settings& m_settings;
    QPointer<Waveform2DModel> m_raw;
    QPointer<GraphicProductsModel> m_products;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
