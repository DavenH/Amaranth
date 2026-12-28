#pragma once

#include <functional>
#include <memory>

#include <QPointer>
#include <QPointF>

#include "GraphicCompletion.h"
#include "SurfaceOverlaySource.h"
#include "domain/PresetSession.h"
#include "domain/SurfaceAuthoring.h"
#include "presentation/AuthoredPointInputTarget.h"

Q_MOC_INCLUDE("WaveformViewportModel.h")

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;
class Spectrum2DModel;
class Waveform2DModel;
class WaveformViewportModel;

// Toolkit input and settlement transport over the session's surface domain.
// Owning paint, selection and linked hover remain below this facade.
class SurfaceOverlayModel final :
        public SurfaceOverlaySource
    ,   public AuthoredPointInputTarget
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool pressed READ pressed NOTIFY changed)
    Q_PROPERTY(qulonglong pressedToken READ pressedToken NOTIFY changed)
    Q_PROPERTY(QPointF pointerPosition READ pointerPosition)

public:
    SurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, Waveform2DModel& raw,
                        GraphicProductsModel& products, QObject* parent = nullptr);
    SurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, Spectrum2DModel& raw,
                        GraphicProductsModel& products, QObject* parent = nullptr);
    ~SurfaceOverlayModel() override;

    PointOverlaySource* source() { return this; }
    bool valid() const { return m_valid; }
    bool pressed() const;
    qulonglong pressedToken() const { return pressed() ? m_inputToken : 0; }
    QPointF pointerPosition() const { return m_pointer; }
    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_points; }
    std::shared_ptr<const SurfaceOverlayProduct> surfaceSnapshot() const override { return m_surface; }
    Q_INVOKABLE void hoverAt(CycleQt::WaveformViewportModel* viewport, qreal x, qreal y, int modifiers);
    Q_INVOKABLE void leave() override;
    Q_INVOKABLE void viewChanged(CycleQt::WaveformViewportModel* viewport);
    int tool() const;
    bool selectTool(int tool);
    bool eraseSelected();
    bool connectSelected();
    bool extrudeSelected();

    NumericCurveSource* curveSource() const override;
    int inputCursor(bool middle) const override;
    bool inputWheel(float deltaY, bool smooth, bool shift, bool command) override;
    void inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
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
    void directViewChanged(const PointInteractionContext& context) override;
    void notifyingViewChanged(const PointInteractionContext& context) override;
    void inputViewReleased() override;

Q_SIGNALS:
    void feedback(const QString& message);

private:
    using Round = GraphicCompletion::Round;

    SurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, GraphicProductsModel& products,
                        SurfaceAuthoring::Panel panel, QObject* parent);
    template<class Producer> void bindProducer(Producer& raw);
    bool changeSelectedTopology(bool (SurfaceAuthoring::*command)(SurfaceAuthoring::Panel));
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void surfaceAuthoringChanged(unsigned repaints) override;
    void sourceInvalidated();
    void queueRefresh(bool prepare = false);
    void refresh(const Round& round = {});
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void publish();
    void previewPointer(const PointInteractionContext& context, bool hovering = false);
    void notify();
    void retainPendingPaint(MeshSurfaceOverlay::Product& data, int& oppositeCube, bool membershipPending) const;
    void finishOwnedInput(std::uint64_t token, bool notify = true);
    bool settled() const;

    PresetSession& m_session;
    Settings& m_settings;
    MeshLibrary& m_library;
    SurfaceAuthoring::Panel m_panel;
    QPointer<QObject> m_raw;
    QPointer<GraphicProductsModel> m_products;
    QPointer<NumericCurveSource> m_viewSource;
    std::function<bool()> m_rawSettled;
    std::function<bool(const Round&)> m_rawPrepared;
    std::function<qulonglong()> m_rawRevision;
    std::function<void()> m_prepare;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    Round m_notice;
    std::shared_ptr<const PointOverlayProduct> m_points;
    std::shared_ptr<const SurfaceOverlayProduct> m_surface;
    QPointF m_pointer;
    std::uint64_t m_inputToken {};
    std::uint64_t m_publishedInputToken {};
    qulonglong m_preparedRevision {};
    qulonglong m_scratchRevision {};
    int m_stage {};
    int m_cursor {};
    bool m_valid {};
    bool m_changedPending {};
    bool m_pending { true };
    bool m_invalidated {};
    bool m_queued {};
};

}
