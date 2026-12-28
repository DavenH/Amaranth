#pragma once

#include <memory>

#include <QPointer>
#include <QPointF>

#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>

#include "GraphicCompletion.h"
#include "SurfaceOverlaySource.h"
#include "domain/PresetSession.h"
#include "presentation/AuthoredPointInputTarget.h"

Q_MOC_INCLUDE("WaveformViewportModel.h")

class CycleEngineBootstrap;

namespace CycleQt {

class EnvelopeSurfaceAuthoring;
class EnvelopeSurfaceModel;
class GraphicProductsModel;
class SurfacePointSelection;
class WaveformViewportModel;

// Toolkit input and completion transport over the session's E3 owner. Owning
// paint stays here; source preparation, storage and interaction stay in the host.
class EnvelopeSurfaceOverlayModel final :
        public SurfaceOverlaySource
    ,   public AuthoredPointInputTarget
    ,   private PresetSession::Listener
    ,   private CycleMorphDocument::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool pressed READ pressed NOTIFY changed)
    Q_PROPERTY(qulonglong pressedToken READ pressedToken NOTIFY changed)
    Q_PROPERTY(QPointF pointerPosition READ pointerPosition)

public:
    EnvelopeSurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, EnvelopeSurfaceModel& numeric,
                                GraphicProductsModel& products, QObject* parent = nullptr);
    ~EnvelopeSurfaceOverlayModel() override;

    PointOverlaySource* source() { return this; }
    bool valid() const { return m_valid; }
    bool pressed() const;
    qulonglong pressedToken() const { return pressed() ? m_inputToken : 0; }
    QPointF pointerPosition() const { return m_pointer; }
    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_points; }
    std::shared_ptr<const SurfaceOverlayProduct> surfaceSnapshot() const override { return m_surface; }
    const SurfacePointSelection& selection() const;
    int tool() const;
    bool selectTool(int tool);
    bool eraseSelected();
    bool connectSelected();
    bool extrudeSelected();
    Q_INVOKABLE void setMouseOver(bool mouseOver);
    Q_INVOKABLE void viewChanged(CycleQt::WaveformViewportModel* viewport);

    NumericCurveSource* curveSource() const override;
    int inputCursor(bool middle) const override;
    bool inputWheel(float deltaY, bool smooth, bool shift, bool command) override;
    void inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    void leave() override;
    std::uint64_t inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    bool inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const override;
    bool inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                   const NumericCurveSource* viewed) override;
    void inputRelease(const PointInteractionContext& context, std::uint64_t token,
                      const NumericCurveSource* viewed) override;
    void inputFinish(std::uint64_t token) override;
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext& context) override;
    bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const override;
    bool updateView(const PointInteractionContext& context, const MeshLibrary::LayerTarget& target,
                    const std::function<void(Vertex2)>& install) override;
    void directViewChanged(const PointInteractionContext& context) override;
    void notifyingViewChanged(const PointInteractionContext& context) override;
    void inputViewReleased() override;

Q_SIGNALS:
    void feedback(const QString& message);

private:
    using Round = GraphicCompletion::Round;

    bool changeSelectedTopology(bool (EnvelopeSurfaceAuthoring::*command)());

    void sessionChanged(unsigned changes) override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void vertexInspectorChanged() override;
    void vertexDisplayChanged() override;
    void envelopeSurfaceChanged() override;
    void morphChanged(const CycleMorphDocument::Change& change) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void queueRefresh(bool prepare = true);
    void queueInputFlush();
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void install(bool visible);
    void notify();
    void publish();
    void previewPointer(const PointInteractionContext& context, bool hovering = false);
    bool sourceCurrent() const;
    void finishOwnedInput(std::uint64_t token, bool notify = true);

    PresetSession& m_session;
    MeshLibrary& m_library;
    EnvelopeSurfaceAuthoring& m_authoring;
    QPointer<EnvelopeSurfaceModel> m_numeric;
    QPointer<GraphicProductsModel> m_products;
    QPointer<NumericCurveSource> m_viewSource;
    std::shared_ptr<const PointOverlayProduct> m_points;
    std::shared_ptr<const SurfaceOverlayProduct> m_surface;
    Round m_notice;
    QPointF m_pointer;
    std::uint64_t m_inputToken {};
    std::uint64_t m_publishedInputToken {};
    int m_primary { Vertex::Time };
    int m_cursor {};
    bool m_valid {};
    bool m_pending { true };
    bool m_flushQueued {};
    bool m_selectionPending {};
    bool m_changedPending {};
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<CycleMorphDocument::Subscription> m_morphSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
