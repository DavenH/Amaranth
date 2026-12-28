#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include <QPointer>
#include <QString>

#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>
#include <App/SpectrumGraphicSource.h>
#include <App/GraphicProductsSource.h>

#include "GraphicCompletion.h"
#include "NumericCurveSource.h"
#include "Spectrum2DSource.h"
#include "domain/AuthoredSourceIntent.h"
#include "domain/CurveGuideTagCapture.h"
#include "domain/PresetSession.h"

Q_MOC_INCLUDE("WaveformViewportModel.h")

class CycleEngineBootstrap;
class LogRegions;
class Settings;

namespace CycleQt {

class GraphicProductsModel;
class WaveformViewportModel;

// Projection of one cached processed column and one independently authored curve.
// The engine/session outlive this serialized control-thread projection.
class Spectrum2DModel final :
        public Spectrum2DSource
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(int status READ status NOTIFY changed)
    Q_PROPERTY(int group READ group NOTIFY changed)
    Q_PROPERTY(int layer READ layer NOTIFY changed)
    Q_PROPERTY(bool mouseOver READ mouseOver NOTIFY hoverChanged)
    Q_PROPERTY(int closestHarmonic READ closestHarmonic NOTIFY hoverChanged)

public:
    Spectrum2DModel(CycleEngineBootstrap& engine, PresetSession& session,
                    GraphicProductsModel& products, QObject* parent = nullptr);
    ~Spectrum2DModel() override;

    NumericCurveSource* source() { return &m_source; }
    QString title() const { return m_title; }
    int status() const { return static_cast<int>(m_publication.status); }
    int group() const { return m_publication.group; }
    int layer() const { return m_publication.layer; }
    bool mouseOver() const { return m_hover.mouseOver; }
    int closestHarmonic() const { return m_hover.closestHarmonic; }
    // Serialized domain handoff only; topology links never enter QML or painting.
    const SpectrumGraphicSource::Publication& preparedPublication() const { return m_publication; }
    qulonglong preparationRevision() const { return m_preparationRevision; }
    bool isSettled() const;
    // Quiet Source preparation installed for this exact completion delivery.
    bool preparedFor(const GraphicCompletion::Round& round) const {
        return m_notice && m_notice->round == round;
    }
    std::shared_ptr<const Spectrum2DPresentation::Prepared> preparedSpectrum() const override { return m_prepared; }
    Spectrum2DPresentation::State hoverState() const override { return m_hover; }

    Q_INVOKABLE void updatePointer(CycleQt::WaveformViewportModel* viewport, qreal x, qreal y, bool inside);

Q_SIGNALS:
    void changed();
    void preparationInvalidated();
    void preparationSettled();
    void feedback(const QString& message);
    void errorOccurred(const QString& message);

private:
    enum Refresh : unsigned { Bars = 1, Curve = 2, Activity = 4, Material = 8, Prepared = 16, Tags = 32 };
    using Intent = AuthoredSourceIntent::Pending;

    struct PreparedRead {
        MeshLibrary::LayerTarget target;
        Mesh* expected {};
    };

    struct CompletionNotice {
        GraphicCompletion::Round round;
        NumericCurveSource::Changes source;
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
    bool selectedSourceChanged() const;
    bool curveNeedsPreparation(unsigned requests, const CycleMorphDocument::Snapshot& morph, bool seeded = false) const;
    void queueRefresh(unsigned requests);
    bool canRefreshLocal() const;
    void refreshLocal();
    void prepareCompleted(const GraphicCompletion::Round& round);
    void publishCompleted(const GraphicCompletion::Round& round);
    void providerRetired();
    void notifyCompleted(const NumericCurveSource::Changes& source, const GraphicCompletion::Round& round = {});
    void settleInput();
    void refresh(unsigned requests, Intent intent, const GraphicCompletion::Round& round);
    bool refreshCurve(unsigned requests, Intent intent, const GraphicCompletion::Round& round,
                      std::optional<CurveLayer>& curve);
    CurveLayer prepareCurve(Intent intent, float progress, const CompletedGraphicRound& round,
                            const SpectrumGraphicSource::Publication* prepared = nullptr);
    bool refreshCurveMetadata(unsigned requests);
    bool prepareSpectrum(const CompletedGraphicRound& round);
    void copyColumn(Spectrum2DPresentation::Prepared& prepared, const GraphicProductsSource::Columns& columns, int index);
    void copyRamp(int key, std::vector<float>& destination);
    QString pointerReadout(float worldX, float worldY, int harmonic) const;
    bool pointerReady() const;
    void publishHover(Spectrum2DPresentation::State state);
    bool updatePointSize();
    bool numericRefreshPending() const;
    CurveGuideTagPublication captureTags();
    void reportUnavailable();

    unsigned m_pending {};
    unsigned m_refreshDepth {};
    bool m_refreshQueued {};
    bool m_settlementPending {};
    bool m_spectrumNotificationPending {};
    bool m_pointSizeNotificationPending {};
    bool m_changedNotificationPending {};
    int m_columnIndex { -1 };
    int m_firstColumnSize {};
    int m_hoverHarmonicCount {};
    std::uint64_t m_selectedSlotStamp {};
    std::uint64_t m_publishedLoadGeneration {};
    std::uint64_t m_pointerSequence {};
    std::uint64_t m_hoverEpoch {};
    double m_logFrequencyTensionScale {};
    qulonglong m_preparationRequests {};
    qulonglong m_preparationRevision {};
    qulonglong m_preparedReads {};
    qulonglong m_sourceCopies {};
    qulonglong m_spectrumPublications {};
    qulonglong m_columnCopies {};
    qulonglong m_copiedColumnValues {};
    qulonglong m_rampCopies {};
    qulonglong m_copiedRampValues {};
    qulonglong m_hoverQueries {};
    qulonglong m_readouts {};
    Spectrum2DPresentation::State m_hover;
    CycleMorphDocument::Snapshot m_observedMorph;
    AuthoredSourceIntent m_intents;
    SpectrumGraphicSource m_graphics;
    CurveGuideTagCapture m_tagCapture;
    SpectrumGraphicSource::Publication m_publication;
    std::optional<PreparedRead> m_preparedRead;
    std::optional<CompletionNotice> m_notice;
    NumericCurveSource m_source;
    QString m_title;
    std::shared_ptr<const GraphicProductsSource::Columns> m_columns;
    std::shared_ptr<const Spectrum2DPresentation::Prepared> m_prepared;
    QPointer<GraphicProductsModel> m_products;
    MeshLibrary& m_library;
    CycleMorphDocument& m_morph;
    Settings& m_settings;
    LogRegions& m_logRegions;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
