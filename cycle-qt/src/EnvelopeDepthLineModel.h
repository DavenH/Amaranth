#pragma once

#include <memory>
#include <optional>

#include <QPointer>

#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

#include "DepthLineSource.h"
#include "GraphicCompletion.h"
#include "domain/PresetSession.h"

class Settings;
class SingletonRepo;

namespace CycleQt {

class EnvelopeCurveModel;
class GraphicProductsModel;

// Ordinary Envelope rails over a certified prepared source. No rasterization,
// Guide resources or topology reaches this immutable paint publication.
class EnvelopeDepthLineModel final :
        public DepthLineSource
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::DepthLineSource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY changed)

public:
    EnvelopeDepthLineModel(SingletonRepo& repo, PresetSession& session, EnvelopeCurveModel& curve,
                          QObject* parent = nullptr);
    ~EnvelopeDepthLineModel() override;

    DepthLineSource* source() { return this; }
    std::shared_ptr<const DepthLinePresentation::Prepared> preparedDepthLines() const override { return m_prepared; }
    State presentationState() const override { return m_state; }
    bool valid() const { return m_state.visible; }
    qulonglong revision() const { return m_revision; }
    Q_INVOKABLE void refreshPresentationMetadata();

private:
    using Round = GraphicCompletion::Round;

    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void refresh(const Round& round = {});
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void invalidate();
    void clear(const Round& round = {});
    void notify(const Round& round = {});
    bool currentPublication() const;
    bool updateState();

    DepthLinePresentation::Builder m_builder;
    std::optional<Rasterization::SnapshotView> m_snapshot;
    MeshLibrary::LayerTarget m_target;
    std::shared_ptr<const DepthLinePresentation::Prepared> m_prepared;
    State m_state { false, 1, 1.f };
    qulonglong m_revision {};
    bool m_notificationPending {};
    Round m_notice;
    Settings& m_settings;
    QPointer<EnvelopeCurveModel> m_curve;
    QPointer<GraphicProductsModel> m_products;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
