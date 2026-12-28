#pragma once

#include <memory>
#include <optional>

#include <QPointer>
#include <QString>

#include <App/CycleMorphDocument.h>
#include <App/EnvelopeSurfaceGraphicSource.h>
#include <UI/ColorGradient.h>

#include "ColumnSurfaceSource.h"
#include "GraphicCompletion.h"
#include "NumericCurveSource.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class EnvelopeSurfaceAuthoring;
class GraphicProductsModel;

// E3 display participant on the existing authored Source completion queue.
// No authoring/input ownership, canonical DSP scheduling or source-family switch.
class EnvelopeSurfaceModel final :
        public ColumnSurfaceSource
    ,   private PresetSession::Listener
    ,   private CycleMorphDocument::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)

public:
    EnvelopeSurfaceModel(CycleEngineBootstrap& engine, PresetSession& session,
                         GraphicProductsModel& products, QObject* parent = nullptr);
    ~EnvelopeSurfaceModel() override;
    NumericCurveSource* source() { return m_metadataLifetime.data(); }
    static QString title();
    bool hasPreparedInput(const PresetSession::SourceLayerRefresh& change) const;
    std::shared_ptr<const ColumnSurfacePresentation::Product> projectSurface(
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) override;
    const std::shared_ptr<const EnvelopeSurfaceGraphicSource::Columns>& publication() const { return m_columns; }

Q_SIGNALS:
    void changed();

private:
    using Columns = EnvelopeSurfaceGraphicSource::Columns;
    using Round = GraphicCompletion::Round;
    struct Notice {
        Round round;
        NumericCurveSource::Changes metadata;
        bool surfaceChanged {};
    };

    void sessionChanged(unsigned changes) override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void vertexDisplayChanged() override;
    void morphChanged(const CycleMorphDocument::Change& change) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void queueRefresh(bool keepInputColumns = false);
    bool inputReady() const;
    std::optional<Rasterization::SnapshotView> constructionSnapshot(
            const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    std::shared_ptr<const Columns> prepareInput(bool restoring);
    bool inputColumnsCurrent(const Columns& columns, const CycleMorphDocument::Snapshot& morph) const;
    std::shared_ptr<const Columns> captureColumns(int width, int primary, MorphPosition morph, bool detailReduced);
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void prepare(const Round& round);
    int currentGroup() const;

    // Outlives owned field teardown; null before metadata destroyed observers run.
    QPointer<NumericCurveSource> m_metadataLifetime;
    Settings& m_settings;
    MeshLibrary& m_library;
    CycleMorphDocument& m_morph;
    EnvelopeSurfaceAuthoring& m_input;
    EnvelopeSurfaceGraphicSource m_graphics;
    NumericCurveSource m_metadata;
    ColorGradient m_palette;
    ColumnSurfacePresentation::Builder m_builder;
    std::optional<ColumnSurfacePresentation::PreparedRectangle> m_prepared;
    std::shared_ptr<const Columns> m_columns;
    std::shared_ptr<const Columns> m_inputColumns;
    std::shared_ptr<const ColumnSurfacePresentation::Product> m_projected;
    ViewportGeometry::Bounds m_projectedBounds {};
    ZoomRect m_projectedZoom;
    std::optional<Notice> m_notice;
    QPointer<GraphicProductsModel> m_products;
    bool m_pending { true };
    qulonglong m_preparations {};
    qulonglong m_copiedSamples {};
    qulonglong m_projections {};
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<CycleMorphDocument::Subscription> m_morphSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
