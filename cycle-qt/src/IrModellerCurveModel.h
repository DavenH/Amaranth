#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

#include "GraphicCompletion.h"
#include "NumericCurveSource.h"
#include "domain/PresetSession.h"

class AppConstants;
class CycleEngineBootstrap;
class IrModeller;
class IrModellerGraphicProduct;
class IrModellerWaveProduct;
class Settings;

namespace IrModellerGraphicPresentation {
    struct Prepared;
}

namespace CycleQt {

class GraphicProductsModel;

class IrModellerCurveModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)

public:
    // The engine/session outlive this serialized GUI/control-thread projection.
    IrModellerCurveModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~IrModellerCurveModel() override;
    void bindProducts(GraphicProductsModel& products);

    NumericCurveSource* source() { return &m_source; }
    qulonglong authoredCopies() const { return m_authoredCopies; }
    qulonglong overlayCopies() const { return m_overlayCopies; }
    qulonglong graphicPrepares() const { return m_graphicPrepares; }
    std::shared_ptr<const IrModellerGraphicPresentation::Prepared> preparedGraphic() const { return m_preparedGraphic; }
    bool ordinaryPointRefreshAvailable() const;
    std::optional<GraphicProductsSource::IrRawReceipt> admittedRaw(const GraphicCompletion::Round& round) const;

Q_SIGNALS:
    void graphicChanged();
    // Local binding refresh can complete with identical empty numeric data.
    void authoringChanged();

private:
    using Round = GraphicCompletion::Round;

    struct Notice {
        Round round;
        NumericCurveSource::Changes source;
    };

    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void queueRefresh();
    void invalidateQueuedRefresh();
    void refreshCurve();
    NumericCurveSource::Changes installCurve();
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    bool currentRawTarget(const MeshLibrary::LayerTarget& target) const;
    bool currentRawReceipt(const GraphicProductsSource::IrRawReceipt& receipt) const;
    bool refreshGraphic();
    CurveState readState() const;
    CurveMetadata readMetadata() const;

    bool m_refreshQueued {};
    bool m_graphicChangePending {};
    std::uint64_t m_refreshRevision {};
    qulonglong m_authoredCopies {};
    qulonglong m_overlayCopies {};
    qulonglong m_graphicPrepares {};
    std::optional<MeshLibrary::LayerTarget> m_pendingRaw;
    std::optional<Notice> m_notice;
    // These outlive the numeric source's destruction notifications.
    std::shared_ptr<const IrModellerGraphicProduct> m_graphicProduct;
    std::shared_ptr<const IrModellerGraphicPresentation::Prepared> m_preparedGraphic;
    NumericCurveSource m_source;
    CurveLayer m_overlay;
    Rasterization::SnapshotView m_renderProduct;
    std::shared_ptr<const IrModellerWaveProduct> m_waveProduct;
    IrModeller& m_owner;
    MeshLibrary& m_library;
    Settings& m_settings;
    const AppConstants& m_constants;
    QPointer<GraphicProductsModel> m_products;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
