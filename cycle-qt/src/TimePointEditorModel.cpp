#include <App/CycleLayerGroups.h>
#include <Inter/TimePointerInteraction.h>
#include <UI/Presentation/CurvePresentation.h>

#include "TimePointEditorModel.h"
#include "domain/SurfaceAuthoring.h"
#include "GraphicProductsModel.h"
#include "PointFeedbackMessage.h"
#include "Waveform2DModel.h"

namespace CycleQt {

TimePointEditorModel::TimePointEditorModel(PresetSession& session, Waveform2DModel& curve,
                                         GraphicProductsModel& products, QObject* parent) :
        PointOverlaySource (parent)
    ,   m_session          (session)
    ,   m_editor           (session.timePoints())
    ,   m_curve            (&curve)
    ,   m_products         (&products) {
    setObjectName(QStringLiteral("timePointEditorModel"));
    m_subscription = session.subscribe(*this);
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const auto& round) { prepareCompleted(round); },
            [this](const auto& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
    connect(&curve, &Waveform2DModel::changed, this, &TimePointEditorModel::refresh);
    connect(&curve, &Waveform2DModel::preparationSettled, this, &TimePointEditorModel::refresh);
    connect(&products, &GraphicProductsModel::preparationSettled, this, &TimePointEditorModel::cacheTimeColumns);
    connect(&products, &QObject::destroyed, this, [this] {
        m_products = nullptr;
        m_timeColumns.reset();
    });
    connect(&curve, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_displayPaint.reset();
        m_displayRound.reset();
        m_curve = nullptr;
        QPointer<TimePointEditorModel> alive(this);
        finishOwnedInput();
        if (!alive) {
            return;
        }
        m_editor.retire();
        if (alive) {
            publish();
        }
    });
    cacheTimeColumns();
    refresh();
}

TimePointEditorModel::~TimePointEditorModel() {
    m_completionSubscription.reset();
    m_subscription.reset();
    if (m_curve) {
        disconnect(m_curve, nullptr, this, nullptr);
    }
    finishOwnedInput(false);
}

NumericCurveSource* TimePointEditorModel::curveSource() const {
    return m_curve ? m_curve->source() : nullptr;
}

qulonglong TimePointEditorModel::geometryRevision() const {
    return m_product ? m_product->geometryRevision : 0;
}

qulonglong TimePointEditorModel::selectionRevision() const {
    return m_product ? m_product->selectionRevision : 0;
}

bool TimePointEditorModel::apply(const std::function<bool()>& operation, bool coordinates,
                                     const std::function<void(Vertex2)>& install) {
    if (!m_curve) {
        return false;
    }
    const auto curve = m_curve;
    const auto products = m_products;
    const auto sequence = m_editor.pointerFeedback().sequence + 1;
    const auto columns = m_timeColumns;
    const auto morph = m_products ? m_products->morph() : CycleMorphDocument::Snapshot {};
    const float progress = float(morph.value(morph.primaryAxis));
    QPointer<TimePointEditorModel> alive(this);
    const bool accepted = operation();
    if (!alive) {
        return accepted;
    }
    const auto pointer = m_editor.pointerFeedback();
    if (accepted && install && pointer.admitted && pointer.sequence == sequence) {
        install(pointer.world);
        if (!alive) {
            return accepted;
        }
    }
    const auto message = pointFeedbackMessage(pointer, sequence, coordinates && products,
            [&] { return pointerCoordinates(pointer, columns, progress); });
    publish();
    if (alive && curve && products && products == m_products && m_curve == curve && message
            && message->matches(m_editor.pointerFeedback())) {
        Q_EMIT feedback(message->text, message->priority, message->hints);
    }
    return accepted;
}

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> TimePointEditorModel::captureView(
        const PointInteractionContext& context) {
    if (!m_curve) {
        return std::nullopt;
    }
    const auto curve = m_curve;
    const auto sequence = m_editor.pointerFeedback().sequence + 1;
    const QPointer<TimePointEditorModel> alive(this);
    const auto target = m_editor.captureViewTarget(context);
    if (!alive || !curve || !target || m_curve != curve || m_editor.pointerFeedback().sequence != sequence
            || !m_editor.isViewTargetCurrent(*target)) {
        return std::nullopt;
    }
    return std::make_pair(*target, m_editor.pointerFeedback().world);
}

bool TimePointEditorModel::viewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return m_curve && m_editor.isViewTargetCurrent(target);
}

bool TimePointEditorModel::updateView(const PointInteractionContext& context,
        const MeshLibrary::LayerTarget& target, const std::function<void(Vertex2)>& install) {
    return apply([&] { return m_editor.viewPointer(context, target); }, true, install);
}

void TimePointEditorModel::directViewChanged(const PointInteractionContext& context) {
    m_session.surfaces().setCurveView(SurfaceAuthoring::Panel::Waveform,
            { context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    m_editor.directViewChanged(context);
    publish();
}

void TimePointEditorModel::notifyingViewChanged(const PointInteractionContext& context) {
    m_session.surfaces().setCurveView(SurfaceAuthoring::Panel::Waveform,
            { context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    m_editor.notifyingViewChanged(context);
    publish();
}

bool TimePointEditorModel::hover(const PointInteractionContext& context) {
    return apply([&] { return m_session.surfaces().hoverCurve(SurfaceAuthoring::Panel::Waveform, context); }, true);
}

void TimePointEditorModel::surfaceAuthoringChanged(unsigned repaints) {
    if ((repaints & SurfaceAuthoring::WaveformCurve) != 0) {
        publish();
    }
}

void TimePointEditorModel::cacheTimeColumns() {
    if (m_products && m_products->isSettled()) {
        m_timeColumns = m_products->timeColumns();
    }
}

juce::String TimePointEditorModel::pointerCoordinates(const PointPointerFeedback& pointer,
        const std::shared_ptr<const GraphicProductsSource::TimeColumns>& columns, float progress) const {
    const int index = columns ? TimePointerInteraction::coordinateColumnIndex(progress, columns->records.size()) : -1;
    if (index < 0) {
        return CurvePresentation::pointerCoordinates(pointer.world.x, pointer.world.y);
    }
    const auto& record = columns->records[std::size_t(index)];
    return TimePointerInteraction::coordinates(
            { columns->samples.data() + record.offset, record.count }, pointer.world.x);
}

std::uint64_t TimePointEditorModel::pressToken(const PointInteractionContext& context) {
    if (!m_curve) {
        return 0;
    }
    QPointer<TimePointEditorModel> alive(this);
    const auto token = m_editor.press(context, [alive](std::uint64_t accepted) {
        if (alive) {
            alive->m_inputToken = accepted;
            if (!alive->m_curve) {
                alive->finishOwnedInput(false);
            }
        }
    });
    if (!alive) {
        return 0;
    }
    publish();
    return alive && ownsInput(token) ? token : 0;
}

bool TimePointEditorModel::drag(const PointInteractionContext& context, std::uint64_t token) {
    return ownsInput(token) && apply([&] { return m_editor.drag(context); }, true);
}

bool TimePointEditorModel::release(const PointInteractionContext& context, std::uint64_t token) {
    if (!ownsInput(token)) {
        return false;
    }
    m_inputToken = 0;
    return apply([&] { return m_editor.release(context); });
}

bool TimePointEditorModel::finishInput(std::uint64_t token) {
    return ownsInput(token) && finishOwnedInput();
}

void TimePointEditorModel::leave() {
    QPointer<TimePointEditorModel> alive(this);
    m_editor.leave();
    if (alive) {
        publish();
    }
}

bool TimePointEditorModel::clearSelection(std::uint64_t token) {
    if (!m_curve || (token != 0 ? !ownsInput(token) : m_editor.editing())) {
        return false;
    }
    QPointer<TimePointEditorModel> alive(this);
    const bool accepted = m_editor.deselectAll();
    if (alive) {
        publish();
    }
    return accepted;
}

bool TimePointEditorModel::eraseSelected() {
    if (!m_curve || (m_editor.editing() && !ownsInput(m_inputToken))) {
        return false;
    }
    QPointer<TimePointEditorModel> alive(this);
    const bool accepted = m_editor.eraseSelected();
    if (alive) {
        publish();
    }
    return accepted;
}

bool TimePointEditorModel::selectTool(int tool) {
    if (!m_curve) {
        return false;
    }
    QPointer<TimePointEditorModel> alive(this);
    const bool accepted = m_session.selectAuthoringTool(tool);
    if (alive) {
        publish();
    }
    return accepted;
}

void TimePointEditorModel::refreshPresentationMetadata() {
    QPointer<TimePointEditorModel> alive(this);
    m_editor.refreshFacts();
    if (alive) {
        publish();
    }
}

void TimePointEditorModel::sessionChanged(unsigned changes) {
    QPointer<TimePointEditorModel> alive(this);
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_displayPaint.reset();
        m_displayRound.reset();
        m_editor.retire();
        if (alive) {
            publish();
        }
    } else if ((changes & (PresetSession::GeometryChanged | PresetSession::TimeCurveInvalidated)) != 0) {
        m_editor.awaitPrepared();
        if (alive) {
            publish();
        }
    } else if (changes != 0 && (changes & ~(PresetSession::EditStateChanged | PresetSession::SelectionChanged)) == 0) {
        publish();
    } else {
        refreshPresentationMetadata();
    }
}

void TimePointEditorModel::vertexDisplayChanged() {
    m_editor.refreshPresentationMetadata();
    publish();
}

void TimePointEditorModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == LayerGroups::GroupTime) {
        refreshPresentationMetadata();
    }
}

void TimePointEditorModel::refresh() {
    if (!m_curve) {
        return;
    }
    if (!m_curve->isSettled()) {
        QPointer<TimePointEditorModel> alive(this);
        const bool withdrawnDisplay = m_displayPaint && m_products && m_products->isCurrentRound(m_displayRound)
                && !m_editor.product().valid;
        if (!m_editor.editing() && !withdrawnDisplay) {
            m_editor.awaitPrepared();
        }
        if (alive) {
            publish();
        }
        return;
    }
    QPointer<TimePointEditorModel> alive(this);
    const auto displayed = m_displayRound;
    m_editor.refresh(m_curve->status());
    if (alive && m_displayRound == displayed) {
        if (m_curve && (m_curve->status() == TimeGraphicSource::Status::Ready
                || m_curve->status() == TimeGraphicSource::Status::Empty)) {
            m_displayPaint.reset();
            m_displayRound.reset();
        }
        publish();
    }
}

void TimePointEditorModel::prepareCompleted(const GraphicCompletion::Round& round) {
    if (!m_curve || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_displayPaint = m_editor.prepareDisplay(m_curve->publication());
    m_displayRound = round;
    m_timeColumns = round->timeColumns;
    install(*m_displayPaint);
    m_changedPending = true;
}

void TimePointEditorModel::publishCompleted(const GraphicCompletion::Round& round) {
    if (!m_products || !m_products->isCurrentRound(round) || m_displayRound != round) {
        return;
    }
    if (std::exchange(m_changedPending, false)) {
        Q_EMIT changed();
    }
}

void TimePointEditorModel::install(const TimePointEditor::Product& state) {
    auto product = std::make_shared<PointOverlayProduct>();
    if (m_curve) {
        product->geometry = state.geometry;
        product->selection = state.selection;
        product->selectionOverlay = state.selectionOverlay;
        product->pencilPath = state.pencilPath;
        product->geometryRevision = state.geometryRevision;
        product->selectionRevision = state.selectionRevision;
        product->visible = state.visible && m_curve->hasDisplayPublication();
        product->pointSizeScale = state.pointSizeScale;
        product->interceptScale = state.interceptScale;
    }
    m_product = std::move(product);
}

void TimePointEditorModel::publish() {
    const auto state = m_editor.product();
    if (!state.editing || state.gestureToken != m_inputToken) {
        m_inputToken = 0;
    }
    if (m_displayPaint && state.geometryRevision > m_displayPaint->geometryRevision) {
        m_displayPaint.reset();
        m_displayRound.reset();
    }
    auto paint = state;
    if (m_displayPaint && m_products && m_products->isCurrentRound(m_displayRound)) {
        paint.geometry = m_displayPaint->geometry;
        paint.selection = m_displayPaint->selection;
        paint.geometryRevision = m_displayPaint->geometryRevision;
        paint.selectionRevision = m_displayPaint->selectionRevision;
        paint.visible = paint.geometry && m_editor.presentationVisible();
    }
    install(paint);
    m_valid = m_curve && state.valid;
    m_editing = m_curve && state.editing;
    m_leftEditingAvailable = m_curve && state.leftEditingAvailable;
    m_rightEditingAvailable = m_curve && state.rightEditingAvailable;
    m_nearCurve = m_curve && state.nearCurve;
    m_cursorKind = m_curve ? state.cursorKind : SelectionCursorPresentation::Kind::Cross;
    m_outlineWidth = m_curve ? state.outlineWidth : 1.f;
    m_tool = m_curve ? state.tool : 0;
    m_gestureToken = m_curve ? state.gestureToken : 0;
    m_changedPending = false;
    Q_EMIT changed();
}

bool TimePointEditorModel::ownsInput(std::uint64_t token) const {
    if (token == 0 || token != m_inputToken) {
        return false;
    }
    const auto state = m_editor.product();
    return state.editing && state.gestureToken == token;
}

bool TimePointEditorModel::finishOwnedInput(bool notify) {
    if (!ownsInput(m_inputToken)) {
        m_inputToken = 0;
        return false;
    }
    m_inputToken = 0;
    QPointer<TimePointEditorModel> alive(this);
    const bool accepted = m_editor.finishInput();
    if (alive && notify) {
        publish();
    }
    return accepted;
}

int TimePointEditorModel::inputCursor(bool) const {
    return cursorKind();
}

void TimePointEditorModel::inputHover(const PointInteractionContext& context, const NumericCurveSource*) {
    hover(context);
}

std::uint64_t TimePointEditorModel::inputPress(const PointInteractionContext& context, const NumericCurveSource*) {
    return pressToken(context);
}

bool TimePointEditorModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource*) const {
    return token != 0 && valid() && editing() && gestureToken() == token;
}

bool TimePointEditorModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                                  const NumericCurveSource*) {
    return context && drag(*context, token);
}

void TimePointEditorModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
                                     const NumericCurveSource*) {
    release(context, token);
}

void TimePointEditorModel::inputFinish(std::uint64_t token) { finishInput(token); }
void TimePointEditorModel::inputViewReleased() {}

}
