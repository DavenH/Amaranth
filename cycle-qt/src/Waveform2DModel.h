#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include <QPointer>
#include <QString>

#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>
#include <App/TimeGraphicSource.h>

#include "NumericCurveSource.h"
#include "GraphicCompletion.h"
#include "domain/AuthoredSourceIntent.h"
#include "domain/CurveGuideTagCapture.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;

// Selected authored Time curve over C1's repository rasterizer. The canonical
// provider completes morph/Scratch preparation before this owning publication.
class Waveform2DModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(int status READ statusValue NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    Waveform2DModel(CycleEngineBootstrap& engine, PresetSession& session,
                    GraphicProductsModel& products, QObject* parent = nullptr);
    ~Waveform2DModel() override;

    NumericCurveSource* source() { return &m_source; }
    std::shared_ptr<const WaveformSnapshot> waveform() const { return m_source.curve(); }
    TimeGraphicSource::Status status() const { return m_publication.status; }
    const TimeGraphicSource::Publication& publication() const { return m_publication; }
    int statusValue() const { return static_cast<int>(status()); }
    QString error() const { return m_error; }
    // Ready/Empty paint exists, including an intentionally retained failed read.
    bool hasDisplayPublication() const { return m_hasDisplayPublication; }
    bool isSettled() const;
    // Quiet Source preparation installed for this exact completion delivery.
    bool preparedFor(const GraphicCompletion::Round& round) const {
        return m_receipt && m_receipt->round == round;
    }
    qulonglong preparationRevision() const { return m_preparationRequests; }

Q_SIGNALS:
    void changed();
    void preparationSettled();
    void preparationInvalidated();
    void errorOccurred(const QString& message);

private:
    enum Refresh : unsigned { Pull = 1, Curve = 2, Prepared = 4, Tags = 8 };
    using Intent = AuthoredSourceIntent::Pending;
    using Round = GraphicCompletion::Round;

    struct Receipt {
        Round round;
        NumericCurveSource::Changes source;
        bool changed {};
    };

    struct Identity {
        std::uint64_t generation {};
        std::uint64_t slot {};
        int layer { -1 };

        bool operator==(const Identity& other) const;
    };

    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void processingStageChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void layerAdded(int group, int index, MeshLibrary::ChangeCause cause) override;
    void layerRemoved(int group, int index, MeshLibrary::ChangeCause cause) override;
    void membershipChanged(int group, MeshLibrary::ChangeCause cause);
    void dependencyChanged(int group);
    Identity selectedIdentity() const;
    void queueRefresh(unsigned requests);
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    Round localRound() const;
    void refreshLocal();
    void clearProvider();
    bool refresh(unsigned requests, Intent intent, const Round& round);
    bool prepareCurve(Intent intent, float progress, const Round& round);
    void captureCurve();
    CurveGuideTagPublication captureTags();
    NumericCurveSource::Changes install(bool prepared, CurveGuideTagPublication tags);
    void updateError();

    unsigned m_pending {};
    bool m_refreshQueued {};
    bool m_hasDisplayPublication {};
    bool m_changedPending {};
    std::optional<Receipt> m_receipt;
    qulonglong m_preparationRequests {};
    qulonglong m_sourceCopies {};
    qulonglong m_copiedValues {};
    Identity m_identity;
    CycleMorphDocument::Snapshot m_observedMorph;
    AuthoredSourceIntent m_intents;
    TimeGraphicSource m_graphics;
    CurveGuideTagCapture m_tagCapture;
    TimeGraphicSource::Publication m_publication;
    NumericCurveSource m_source;
    QString m_error;
    std::shared_ptr<const WaveformSnapshot> m_waveform;
    QPointer<GraphicProductsModel> m_products;
    MeshLibrary& m_library;
    CycleMorphDocument& m_morph;
    Settings& m_settings;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
