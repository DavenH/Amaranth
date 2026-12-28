#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <QPointer>

#include <App/GraphicProductsSource.h>

#include "GraphicCompletion.h"
#include "PointOverlaySource.h"
#include "presentation/AuthoredPointInputTarget.h"
#include "domain/PresetSession.h"
#include "domain/TimePointEditor.h"

namespace CycleQt {

class Waveform2DModel;
class NumericCurveSource;
class GraphicProductsModel;

// Projects the session-owned Time edit and owns only its accepted input token.
class TimePointEditorModel final :
        public PointOverlaySource
    ,   public AuthoredPointInputTarget
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PointOverlaySource* source READ source CONSTANT)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool editing READ editing NOTIFY changed)
    Q_PROPERTY(bool leftEditingAvailable READ leftEditingAvailable NOTIFY changed)
    Q_PROPERTY(bool rightEditingAvailable READ rightEditingAvailable NOTIFY changed)
    Q_PROPERTY(bool nearCurve READ nearCurve NOTIFY changed)
    Q_PROPERTY(int cursorKind READ cursorKind NOTIFY changed)
    Q_PROPERTY(float outlineWidth READ outlineWidth NOTIFY changed)
    Q_PROPERTY(int tool READ tool NOTIFY changed)
    Q_PROPERTY(qulonglong gestureToken READ gestureToken NOTIFY changed)
    Q_PROPERTY(qulonglong geometryRevision READ geometryRevision NOTIFY changed)
    Q_PROPERTY(qulonglong selectionRevision READ selectionRevision NOTIFY changed)

public:
    TimePointEditorModel(PresetSession& session, Waveform2DModel& curve,
                         GraphicProductsModel& products, QObject* parent = nullptr);
    ~TimePointEditorModel() override;

    PointOverlaySource* source() { return this; }
    NumericCurveSource* curveSource() const override;
    std::shared_ptr<const PointOverlayProduct> snapshot() const override { return m_product; }
    bool valid() const { return m_valid; }
    bool editing() const { return m_editing; }
    bool leftEditingAvailable() const { return m_leftEditingAvailable; }
    bool rightEditingAvailable() const { return m_rightEditingAvailable; }
    bool nearCurve() const { return m_nearCurve; }
    int cursorKind() const { return static_cast<int>(m_cursorKind); }
    float outlineWidth() const { return m_outlineWidth; }
    int tool() const { return m_tool; }
    qulonglong gestureToken() const { return m_gestureToken; }
    qulonglong geometryRevision() const;
    qulonglong selectionRevision() const;
    bool hover(const PointInteractionContext& context);
    void leave() override;
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext& context) override;
    bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const override;
    bool updateView(const PointInteractionContext& context, const MeshLibrary::LayerTarget& target,
                    const std::function<void(Vertex2)>& install) override;
    void directViewChanged(const PointInteractionContext& context) override;
    void notifyingViewChanged(const PointInteractionContext& context) override;
    std::uint64_t pressToken(const PointInteractionContext& context);
    bool drag(const PointInteractionContext& context, std::uint64_t token);
    bool release(const PointInteractionContext& context, std::uint64_t token);
    bool finishInput(std::uint64_t token);
    bool clearSelection(std::uint64_t token = 0);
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
    void surfaceAuthoringChanged(unsigned repaints) override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void refresh();
    void publish();
    void prepareCompleted(const GraphicCompletion::Round& round);
    void publishCompleted(const GraphicCompletion::Round& round);
    void install(const TimePointEditor::Product& state);
    bool ownsInput(std::uint64_t token) const;
    bool finishOwnedInput(bool notify = true);
    bool apply(const std::function<bool()>& operation, bool coordinates = false,
               const std::function<void(Vertex2)>& install = {});
    juce::String pointerCoordinates(const PointPointerFeedback& pointer,
            const std::shared_ptr<const GraphicProductsSource::TimeColumns>& columns, float progress) const;
    void cacheTimeColumns();

    bool m_valid {};
    bool m_editing {};
    bool m_leftEditingAvailable {};
    bool m_rightEditingAvailable {};
    bool m_nearCurve {};
    float m_outlineWidth { 1.f };
    int m_tool {};
    SelectionCursorPresentation::Kind m_cursorKind { SelectionCursorPresentation::Kind::Cross };
    std::uint64_t m_inputToken {};
    std::uint64_t m_gestureToken {};
    PresetSession& m_session;
    TimePointEditor& m_editor;
    QPointer<Waveform2DModel> m_curve;
    QPointer<GraphicProductsModel> m_products;
    std::shared_ptr<const GraphicProductsSource::TimeColumns> m_timeColumns;
    std::shared_ptr<const PointOverlayProduct> m_product;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
    GraphicCompletion::Round m_displayRound;
    std::optional<TimePointEditor::Product> m_displayPaint;
    bool m_changedPending {};
};

}
