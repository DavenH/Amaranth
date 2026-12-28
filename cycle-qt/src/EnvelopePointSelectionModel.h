#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <QPointer>

#include <UI/Presentation/CurvePresentation.h>

#include "GraphicCompletion.h"
#include "PointOverlaySource.h"
#include "presentation/AuthoredPointInputTarget.h"
#include "domain/EnvelopePointSelection.h"
#include "domain/PresetSession.h"

namespace CycleQt {

class EnvelopeCurveModel;
class GraphicProductsModel;
class NumericCurveSource;

// Toolkit projection of one session-owned Envelope selection. Source preparation
// completes before its owning geometry is handed to input and painting.
class EnvelopePointSelectionModel final :
        public PointOverlaySource
    ,   public AuthoredPointInputTarget
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool pressed READ pressed NOTIFY changed)
    Q_PROPERTY(bool editing READ editing NOTIFY changed)
    Q_PROPERTY(bool leftEditingAvailable READ leftEditingAvailable NOTIFY changed)
    Q_PROPERTY(bool rightEditingAvailable READ rightEditingAvailable NOTIFY changed)
    Q_PROPERTY(qulonglong pressedToken READ pressedToken NOTIFY changed)
    Q_PROPERTY(int cursorKind READ cursorKind NOTIFY changed)
    Q_PROPERTY(float outlineWidth READ outlineWidth NOTIFY changed)
    Q_PROPERTY(bool markersAvailable READ markersAvailable NOTIFY changed)
    Q_PROPERTY(bool loopApplicable READ loopApplicable NOTIFY changed)
    Q_PROPERTY(bool loopSelected READ loopSelected NOTIFY changed)
    Q_PROPERTY(bool sustainApplicable READ sustainApplicable NOTIFY changed)
    Q_PROPERTY(bool sustainSelected READ sustainSelected NOTIFY changed)

public:
    EnvelopePointSelectionModel(PresetSession& session, EnvelopeCurveModel& curve, QObject* parent = nullptr);
    ~EnvelopePointSelectionModel() override;

    PointOverlaySource* source() { return this; }
    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_product; }
    bool valid() const;
    bool pressed() const { return m_inputToken != 0; }
    bool editing() const { return m_selection.editing(); }
    bool leftEditingAvailable() const { return valid() && m_state.leftEditingAvailable; }
    bool rightEditingAvailable() const { return valid() && m_state.rightEditingAvailable; }
    qulonglong pressedToken() const { return m_inputToken; }
    int cursorKind() const { return static_cast<int>(m_state.cursorKind); }
    float outlineWidth() const { return CurvePresentation::outlineWidth(m_state.nearCurve); }
    bool markersAvailable() const { return m_markersAvailable; }
    bool loopApplicable() const { return m_state.loopApplicable; }
    bool loopSelected() const { return m_state.loopSelected; }
    bool sustainApplicable() const { return m_state.sustainApplicable; }
    bool sustainSelected() const { return m_state.sustainSelected; }

    bool hover(const PointInteractionContext& context);
    void leave() override;
    std::uint64_t pressToken(const PointInteractionContext& context);
    bool drag(const PointInteractionContext& context, std::uint64_t token);
    bool release(const PointInteractionContext& context, std::uint64_t token);
    bool finishInput(std::uint64_t token);
    bool cancelPress(std::uint64_t token);
    bool deselectAll();
    Q_INVOKABLE bool eraseSelected();
    int tool() const;
    bool selectTool(int tool);
    NumericCurveSource* curveSource() const override;
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext& context) override;
    bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const override;
    bool updateView(const PointInteractionContext& context, const MeshLibrary::LayerTarget& target,
                    const std::function<void(Vertex2)>& install) override;
    void directViewChanged(const PointInteractionContext& context) override;
    void notifyingViewChanged(const PointInteractionContext& context) override;
    bool completeViewRelease();
    Q_INVOKABLE qulonglong captureTarget();
    Q_INVOKABLE bool toggleMarker(qulonglong target, bool loop);

    int inputCursor(bool middle) const override;
    void inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    std::uint64_t inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    bool inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const override;
    bool inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                   const NumericCurveSource* viewed) override;
    void inputRelease(const PointInteractionContext& context, std::uint64_t token,
                      const NumericCurveSource* viewed) override;
    void inputFinish(std::uint64_t token) override;
    void inputViewReleased() override;

Q_SIGNALS:
    void feedback(const QString& text, int priority, const QVariant& hints);

private:
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void refresh();
    void prepareCompleted(const GraphicCompletion::Round& round);
    void publishCompleted(const GraphicCompletion::Round& round);
    void install(const EnvelopePointSelection::Product& state);
    void publish();
    bool ownsInput(std::uint64_t token) const;
    bool finishOwnedInput(bool notify = true);
    bool apply(const std::function<bool(EnvelopePointSelection&)>& operation, bool coordinates = false,
               const std::function<void(Vertex2)>& install = {});

    PresetSession& m_session;
    EnvelopePointSelection& m_selection;
    QPointer<EnvelopeCurveModel> m_curve;
    QPointer<GraphicProductsModel> m_products;
    std::optional<EnvelopePointSelection::Product> m_displayPaint;
    GraphicCompletion::Round m_displayRound;
    EnvelopePointSelection::Product m_state;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    bool m_changedPending {};
    std::uint64_t m_inputToken {};
    bool m_valid {};
    bool m_markersAvailable {};
};

}
