#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <QPointer>

#include <UI/Presentation/SelectionCursorPresentation.h>

#include "PointOverlaySource.h"
#include "presentation/AuthoredPointInputTarget.h"
#include "domain/GuidePointEditor.h"
#include "domain/PresetSession.h"

namespace CycleQt {

class GuideCurveModel;
class NumericCurveSource;

// Toolkit projection of the session-owned semantic editor. Coordinates remain
// in the shared owning publication; this adapter never copies their arrays.
class GuidePointEditorModel final :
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
    Q_PROPERTY(int tool READ tool NOTIFY changed)
    Q_PROPERTY(qulonglong geometryRevision READ geometryRevision NOTIFY changed)
    Q_PROPERTY(qulonglong selectionRevision READ selectionRevision NOTIFY changed)

public:
    GuidePointEditorModel(PresetSession& session, GuideCurveModel& curve, QObject* parent = nullptr);
    ~GuidePointEditorModel() override;

    PointOverlaySource* source() { return this; }
    NumericCurveSource* curveSource() const override;
    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_product; }
    bool valid() const { return m_valid; }
    bool editing() const { return m_editing; }
    bool nearCurve() const { return m_nearCurve; }
    float outlineWidth() const { return m_outlineWidth; }
    int cursorKind() const { return static_cast<int>(m_cursorKind); }
    int tool() const { return m_tool; }
    qulonglong geometryRevision() const;
    qulonglong selectionRevision() const;
    bool hover(const GuidePointEditor::Context& context);
    void leave() override;
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext& context) override;
    bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const override;
    bool updateView(const PointInteractionContext& context, const MeshLibrary::LayerTarget& target,
                    const std::function<void(Vertex2)>& install) override;
    void directViewChanged(const PointInteractionContext& context) override;
    void notifyingViewChanged(const PointInteractionContext& context) override;
    std::uint64_t pressToken(const GuidePointEditor::Context& context);
    bool drag(const GuidePointEditor::Context& context, std::uint64_t token);
    bool release(const GuidePointEditor::Context& context, std::uint64_t token);
    bool cancel(std::uint64_t token);
    bool escape(std::uint64_t token);
    bool deselectAll(std::uint64_t token = 0);
    bool eraseSelected();
    Q_INVOKABLE bool selectTool(int tool);
    Q_INVOKABLE void refreshPresentationMetadata();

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
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void guideInputRetiring(const MeshLibrary::LayerTarget& target) override;
    void refresh();
    void publish();
    bool ownsInput(std::uint64_t token) const;
    bool cancelOwnedInput(bool notify = true);
    bool apply(const std::function<bool()>& operation, bool coordinates = false,
               const std::function<void(Vertex2)>& install = {});

    bool m_valid {};
    bool m_editing {};
    bool m_nearCurve {};
    float m_outlineWidth { 1.f };
    int m_tool {};
    SelectionCursorPresentation::Kind m_cursorKind { SelectionCursorPresentation::Kind::Cross };
    std::uint64_t m_inputToken {};
    PresetSession& m_session;
    GuidePointEditor& m_editor;
    QPointer<GuideCurveModel> m_curve;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
