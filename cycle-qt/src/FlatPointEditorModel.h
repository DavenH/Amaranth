#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <QPointer>
#include <QVariant>

#include "PointOverlaySource.h"
#include "domain/PresetSession.h"
#include "domain/FlatPointEditor.h"
#include "presentation/AuthoredPointInputTarget.h"

namespace CycleQt {

// Shared Qt capture and owning paint transport; the host owns source completion.
class FlatPointEditorModel :
        public PointOverlaySource
    ,   public AuthoredPointInputTarget
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool editing READ editing NOTIFY changed)
    Q_PROPERTY(bool nearCurve READ nearCurve NOTIFY changed)
    Q_PROPERTY(float outlineWidth READ outlineWidth NOTIFY changed)
    Q_PROPERTY(int cursorKind READ cursorKind NOTIFY changed)
    Q_PROPERTY(bool leftEditingAvailable READ leftEditingAvailable NOTIFY changed)
    Q_PROPERTY(bool rightEditingAvailable READ rightEditingAvailable NOTIFY changed)
    Q_PROPERTY(qulonglong geometryRevision READ geometryRevision NOTIFY changed)
    Q_PROPERTY(qulonglong selectionRevision READ selectionRevision NOTIFY changed)

public:
    using CoordinateFormatter = std::function<juce::String(const PointPointerFeedback&)>;
    using OrdinaryRefresh = std::function<bool()>;

    struct PaintReceipt {
        std::uint64_t revision {};
        std::shared_ptr<const PointOverlayProduct> product;
    };

    FlatPointEditorModel(PresetSession& session, FlatPointEditor& editor, int group,
                         QObject& curveOwner, NumericCurveSource& curveSource,
                         CoordinateFormatter coordinates, OrdinaryRefresh refresh, QObject* parent = nullptr);
    ~FlatPointEditorModel() override;

    // These only project/notify owning paint. They do not adopt domain input,
    // invoke scalar observers, prepare DSP or schedule pending flush work.
    PaintReceipt installPaint(FlatPointEditor::Product state);
    bool notifyPaint(PaintReceipt receipt);

    PointOverlaySource* source() { return this; }
    NumericCurveSource* curveSource() const override;
    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_product; }
    bool valid() const { return curveSource() != nullptr && m_state.valid; }
    bool editing() const { return curveSource() != nullptr && m_state.editing; }
    bool nearCurve() const { return curveSource() != nullptr && m_state.nearCurve; }
    float outlineWidth() const { return curveSource() != nullptr ? m_state.outlineWidth : 1.f; }
    int cursorKind() const { return static_cast<int>(m_state.cursorKind); }
    bool leftEditingAvailable() const { return curveSource() != nullptr && m_state.leftEditingAvailable; }
    bool rightEditingAvailable() const { return curveSource() != nullptr && m_state.rightEditingAvailable; }
    qulonglong geometryRevision() const { return m_product ? m_product->geometryRevision : 0; }
    qulonglong selectionRevision() const { return m_product ? m_product->selectionRevision : 0; }

    int inputCursor(bool) const override { return cursorKind(); }
    void inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    void leave() override;
    std::uint64_t inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) override;
    bool inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const override;
    bool inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                   const NumericCurveSource* viewed) override;
    void inputRelease(const PointInteractionContext& context, std::uint64_t token,
                      const NumericCurveSource* viewed) override;
    void inputFinish(std::uint64_t token) override;
    Q_INVOKABLE bool eraseSelected();

    // This slice keeps viewport wheel navigation and declines middle capture.
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(
            const PointInteractionContext&) override { return std::nullopt; }
    bool viewTargetCurrent(const MeshLibrary::LayerTarget&) const override { return false; }
    bool updateView(const PointInteractionContext&, const MeshLibrary::LayerTarget&,
                    const std::function<void(Vertex2)>&) override { return false; }
    void directViewChanged(const PointInteractionContext& context) override;
    void notifyingViewChanged(const PointInteractionContext& context) override;
    void inputViewReleased() override {}

Q_SIGNALS:
    void feedback(const QString& text, int priority, const QVariant& hints);

protected:
    void refresh();

private:
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void publish();
    void retireCurve();
    void disconnectCurve();
    void queuePending();
    void finishOwnedInput(bool notify = true);
    bool apply(std::function<bool()> operation, bool coordinates = false);

    bool m_flushQueued {};
    bool m_curveRetired {};
    std::uint64_t m_inputToken {};
    std::uint64_t m_paintRevision {};
    FlatPointEditor& m_editor;
    const int m_group;
    QPointer<QObject> m_curveOwner;
    QPointer<NumericCurveSource> m_curveSource;
    CoordinateFormatter m_coordinates;
    OrdinaryRefresh m_refresh;
    FlatPointEditor::Product m_state;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
