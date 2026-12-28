#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QString>

#include <App/EnvelopeGraphicSource.h>
#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>

#include "GraphicCompletion.h"
#include "NumericCurveSource.h"
#include "domain/CurveGuideTagCapture.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;

class EnvelopeCurveModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private CycleMorphDocument::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(int status READ status NOTIFY changed)
    Q_PROPERTY(int group READ group NOTIFY changed)
    Q_PROPERTY(int layer READ layer NOTIFY changed)
    Q_PROPERTY(qulonglong preparationRequests READ preparationRequests NOTIFY changed)
    Q_PROPERTY(qulonglong sourceCopies READ sourceCopies NOTIFY changed)

public:
    // The engine/session outlive this serialized control-thread projection.
    EnvelopeCurveModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    EnvelopeCurveModel(CycleEngineBootstrap& engine, PresetSession& session,
                       GraphicProductsModel& products, QObject* parent = nullptr);
    ~EnvelopeCurveModel() override;

    NumericCurveSource* source() { return &m_source; }
    int status() const { return static_cast<int>(m_publication.status); }
    int group() const { return m_publication.group; }
    int layer() const { return m_publication.layer; }
    qulonglong preparationRequests() const { return m_preparationRequests; }
    qulonglong sourceCopies() const { return m_sourceCopies; }
    // Serialized domain handoff only; topology links never enter QML or painting.
    const EnvelopeGraphicSource::Publication& publication() const { return m_publication; }
    GraphicProductsModel* products() const;
    bool isSettled() const;
    // Paint may retain its owning publication while same-binding input awaits preparation.
    bool retainedDisplayCurrent() const;

Q_SIGNALS:
    void changed();
    void preparationInvalidated();
    void preparationSettled();
    void errorOccurred(const QString& message);

private:
    using Round = GraphicCompletion::Round;

    enum Refresh : unsigned { Prepare = 1, Fit = 2, Metadata = 4, Prepared = 8, Tags = 16 };

    struct PreparedRead {
        MeshLibrary::LayerTarget target;
        const Mesh* expectedMesh {};
        qulonglong envelopeRevision {};
        bool completeOnFailure {};
    };

    struct CompletionNotice {
        Round round;
        NumericCurveSource::Changes source;
    };

    EnvelopeCurveModel(CycleEngineBootstrap& engine, PresetSession& session,
                       GraphicProductsModel* products, QObject* parent);
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void processingStageChanged() override;
    void morphChanged(const CycleMorphDocument::Change& change) override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    bool selectionChanged(int group) const;
    void queueRefresh(unsigned requests);
    void queuePrepared(PreparedRead read, bool waitForCanonical = false);
    void scheduleRefresh();
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    bool resolveCanonical(const Round& round);
    void refresh(unsigned requests, const Round& round = {});
    void prepareCurve(bool fit, const Round& round = {});
    void readPrepared(const PreparedRead& read, const Round& round = {});
    void rejectPrepared(const Round& round = {});
    void adoptPublication(EnvelopeGraphicSource::Publication publication, bool fit, const Round& round = {});
    void publishCurve(std::shared_ptr<const WaveformSnapshot> curve,
                      std::optional<CurveGuideTagPublication> tags = std::nullopt, const Round& round = {});
    void publishChanges(const NumericCurveSource::Changes& changes, const Round& round, bool modelChanged);
    CurveGuideTagPublication captureGuideTags();
    void reportUnavailable(const Round& round = {});
    CurveMetadata readMetadata() const;

    unsigned m_pending {};
    bool m_refreshQueued {};
    bool m_refreshing {};
    bool m_waitingCanonical {};
    bool m_forceTagCapture {};
    bool m_changePending {};
    qulonglong m_preparationRequests {};
    qulonglong m_sourceCopies {};
    qulonglong m_guideEnvelopePreparationRevision {};
    double m_red {};
    double m_blue {};
    // Slot identity for selection boundaries, not a revision of in-place geometry.
    std::uint64_t m_selectedSlotStamp {};
    std::optional<PreparedRead> m_preparedRead;
    std::optional<CompletionNotice> m_notice;
    QPointer<GraphicProductsModel> m_products;
    EnvelopeGraphicSource m_graphics;
    CurveGuideTagCapture m_tagCapture;
    EnvelopeGraphicSource::Publication m_publication;
    // Comparison only; the captured target is checked before consulting the live role.
    const Mesh* m_displayMesh {};
    std::shared_ptr<const VerticalView> m_verticalView;
    NumericCurveSource m_source;
    CycleEngineBootstrap& m_engine;
    MeshLibrary& m_library;
    Settings& m_settings;

    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<CycleMorphDocument::Subscription> m_morphSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
