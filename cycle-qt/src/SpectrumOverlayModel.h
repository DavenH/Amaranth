#pragma once

#include <memory>

#include <QPointer>

#include "DepthLineSource.h"
#include "GraphicCompletion.h"
#include "PointOverlaySource.h"
#include "domain/PresetSession.h"
#include "domain/SpectrumPointSelection.h"
#include "presentation/AuthoredPointInputTarget.h"

Q_MOC_INCLUDE("WaveformViewportModel.h")

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;
class Spectrum2DModel;
class WaveformViewportModel;
class SurfaceAuthoring;

// Toolkit subscriptions, owning projection and physical receipt translation over
// the one session-owned Spectrum domain. The engine/session outlive this facade.
class SpectrumOverlayModel final :
        public PointOverlaySource
    ,   public AuthoredPointInputTarget
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::DepthLineSource* depthSource READ depthSource CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool pressed READ pressed NOTIFY changed)
    Q_PROPERTY(qulonglong pressedToken READ pressedToken NOTIFY changed)
    Q_PROPERTY(bool leftEditingAvailable READ leftEditingAvailable NOTIFY changed)
    Q_PROPERTY(bool rightEditingAvailable READ rightEditingAvailable NOTIFY changed)
    Q_PROPERTY(float outlineWidth READ outlineWidth NOTIFY changed)
    Q_PROPERTY(int cursorKind READ cursorKind NOTIFY changed)

public:
    SpectrumOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, Spectrum2DModel& raw,
                         GraphicProductsModel& products, QObject* parent = nullptr);
    ~SpectrumOverlayModel() override;

    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_product; }
    DepthLineSource* depthSource() const { return m_depthSource.get(); }
    std::shared_ptr<const DepthLinePresentation::Prepared> preparedDepthLines() const { return m_state.depthLines; }
    DepthLineSource::State depthState() const;
    NumericCurveSource* curveSource() const override;
    bool valid() const { return m_state.valid; }
    bool pressed() const { return m_inputToken != 0 && m_state.pressedToken == m_inputToken; }
    qulonglong pressedToken() const { return pressed() ? m_inputToken : 0; }
    bool leftEditingAvailable() const { return m_state.leftSelectionAvailable; }
    bool rightEditingAvailable() const { return m_state.rightSelectionAvailable; }
    float outlineWidth() const { return m_state.outlineWidth; }
    int cursorKind() const { return static_cast<int>(m_state.cursor); }
    bool isSettled() const;
    int tool() const;
    bool selectTool(int tool);
    bool eraseSelected();
    Q_INVOKABLE void updatePointer(CycleQt::WaveformViewportModel* viewport, qreal x, qreal y, bool inside);

    int inputCursor(bool middle) const override;
    void inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    void leave() override;
    std::uint64_t inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    bool inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const override;
    bool inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                   const NumericCurveSource* viewed) override;
    void inputRelease(const PointInteractionContext& context, std::uint64_t token,
                      const NumericCurveSource* viewed) override;
    void inputFinish(std::uint64_t token) override;
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext&) override;
    bool viewTargetCurrent(const MeshLibrary::LayerTarget&) const override;
    bool updateView(const PointInteractionContext&, const MeshLibrary::LayerTarget&,
                    const std::function<void(Vertex2)>&) override;
    void directViewChanged(const PointInteractionContext&) override;
    void notifyingViewChanged(const PointInteractionContext&) override;
    void inputViewReleased() override;

private:
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void surfaceAuthoringChanged(unsigned repaints) override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void queueRefresh();
    void refresh();
    void awaitPrepared();
    void retire();
    void publish();
    void prepareCompleted(const GraphicCompletion::Round& round);
    void publishCompleted(const GraphicCompletion::Round& round);
    void install(const SpectrumPointSelection::Product& state);
    void notifyPending();
    void updateSelectionView(const PointInteractionContext& context, bool notifying);
    bool finishOwnedInput(std::uint64_t token, bool notify = true);

    bool m_refreshQueued {};
    bool m_notificationPending {};
    std::uint64_t m_inputToken {};
    qulonglong m_rawRevision {};
    PresetSession& m_session;
    SpectrumPointSelection& m_domain;
    SurfaceAuthoring& m_surfaces;
    Settings& m_settings;
    SpectrumPointSelection::Product m_state;
    std::optional<SpectrumPointSelection::Product> m_preparedState;
    std::shared_ptr<const PointOverlayPresentation::Geometry> m_preparedInputGeometry;
    GraphicCompletion::Round m_preparedRound;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::unique_ptr<DepthLineSource> m_depthSource;
    QPointer<Spectrum2DModel> m_raw;
    QPointer<GraphicProductsModel> m_products;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
