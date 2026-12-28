#include <utility>

#include "EnvelopePointSelectionModel.h"
#include "EnvelopeCurveModel.h"
#include "GraphicProductsModel.h"
#include "PointFeedbackMessage.h"

namespace CycleQt {

EnvelopePointSelectionModel::EnvelopePointSelectionModel(PresetSession& session, EnvelopeCurveModel& curve,
                                                       QObject* parent) :
        PointOverlaySource (parent)
    ,   m_session          (session)
    ,   m_selection        (session.envelopePoints())
    ,   m_curve            (&curve)
    ,   m_products         (curve.products()) {
    setObjectName(QStringLiteral("envelopePointSelectionModel"));
    m_subscription = session.subscribe(*this);
    if (m_products) {
        m_completionSubscription = m_products->subscribeAuthored(*this,
                [this](const auto& round) { prepareCompleted(round); },
                [this](const auto& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
        connect(m_products, &QObject::destroyed, this, [this] {
            m_products = nullptr;
            m_displayPaint.reset();
            m_displayRound.reset();
            m_selection.discardDecoration();
        });
    }
    connect(&curve, &EnvelopeCurveModel::preparationInvalidated, this, [this] {
        const QPointer<EnvelopePointSelectionModel> alive(this);
        m_selection.awaitPrepared();
        if (alive) {
            publish();
        }
    });
    connect(&curve, &EnvelopeCurveModel::preparationSettled, this, &EnvelopePointSelectionModel::refresh);
    connect(&curve, &EnvelopeCurveModel::changed, this, &EnvelopePointSelectionModel::refresh);
    connect(&curve, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_displayPaint.reset();
        m_displayRound.reset();
        m_selection.discardDecoration();
        m_curve = nullptr;
        const QPointer<EnvelopePointSelectionModel> alive(this);
        finishOwnedInput();
        if (!alive) {
            return;
        }
        m_selection.retire();
        if (alive) {
            publish();
        }
    });
    refresh();
}

EnvelopePointSelectionModel::~EnvelopePointSelectionModel() {
    m_completionSubscription.reset();
    m_subscription.reset();
    if (m_curve) {
        disconnect(m_curve, nullptr, this, nullptr);
    }
    finishOwnedInput(false);
}

bool EnvelopePointSelectionModel::valid() const {
    return m_valid && m_curve && m_curve->isSettled();
}

void EnvelopePointSelectionModel::refresh() {
    if (!m_curve || !m_curve->isSettled()) {
        return;
    }
    const QPointer<EnvelopePointSelectionModel> alive(this);
    const auto curve = m_curve;
    const auto products = m_products;
    const auto round = products ? products->completedPublication() : GraphicCompletion::Round {};
    const auto displayed = m_displayRound;
    const auto publication = curve->publication();
    m_selection.refreshPrepared(publication, [alive, products, round, curve] {
        return alive && curve && alive->m_curve == curve
                && (!round || (products && products->isCurrentRound(round)));
    });
    if (!alive || m_curve != curve || m_displayRound != displayed
            || (round && (!products || !products->isCurrentRound(round)))) {
        return;
    }
    m_displayPaint.reset();
    m_displayRound.reset();
    publish();
}

void EnvelopePointSelectionModel::prepareCompleted(const GraphicCompletion::Round& round) {
    if (!m_curve || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_displayPaint = m_selection.prepareDecoration(m_curve->publication());
    m_displayRound = round;
    install(m_displayPaint ? *m_displayPaint : m_selection.product());
    m_changedPending = true;
}

void EnvelopePointSelectionModel::publishCompleted(const GraphicCompletion::Round& round) {
    if (!m_products || !m_products->isCurrentRound(round) || m_displayRound != round) {
        return;
    }
    if (std::exchange(m_changedPending, false)) {
        Q_EMIT changed();
    }
}

void EnvelopePointSelectionModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_displayPaint.reset();
        m_displayRound.reset();
        m_selection.discardDecoration();
    }
    if ((changes & (PresetSession::DocumentChanged | PresetSession::EnvelopeChanged
            | PresetSession::SelectionChanged | PresetSession::EditStateChanged | PresetSession::MorphChanged)) != 0) {
        const QPointer<EnvelopePointSelectionModel> alive(this);
        const bool geometryCurrent = m_curve && m_curve->isSettled();
        m_selection.refreshFacts(geometryCurrent);
        if (alive && ((m_curve && m_curve->isSettled()) || !m_selection.product().valid)) {
            publish();
        }
    }
}

void EnvelopePointSelectionModel::vertexDisplayChanged() {
    publish();
}

void EnvelopePointSelectionModel::install(const EnvelopePointSelection::Product& state) {
    auto product = std::make_shared<PointOverlayProduct>();
    product->geometry = state.geometry;
    product->selection = state.selection;
    product->selectionOverlay = state.selectionOverlay;
    product->pencilPath = state.pencilPath;
    product->geometryRevision = state.geometryRevision;
    product->selectionRevision = state.selectionRevision;
    product->visible = m_curve && m_curve->retainedDisplayCurrent() && state.visible;
    product->pointSizeScale = state.pointSizeScale;
    m_product = std::move(product);
}

void EnvelopePointSelectionModel::publish() {
    m_state = m_selection.product();
    m_valid = m_state.valid && m_curve && m_curve->isSettled();
    m_markersAvailable = m_state.sustainApplicable && m_curve && m_curve->retainedDisplayCurrent();
    if (m_inputToken != m_state.pressedToken) {
        m_inputToken = 0;
    }
    if (m_displayPaint && m_state.geometryRevision > m_displayPaint->geometryRevision) {
        m_displayPaint.reset();
        m_displayRound.reset();
    }
    const bool completedPaint = m_displayPaint && m_products && m_products->isCurrentRound(m_displayRound);
    if (completedPaint) {
        auto paint = *m_displayPaint;
        paint.pointSizeScale = m_state.pointSizeScale;
        paint.selectionOverlay = m_state.selectionOverlay;
        paint.pencilPath = m_state.pencilPath;
        paint.visible = m_selection.presentationVisible();
        install(paint);
    } else {
        install(m_state);
    }
    m_changedPending = false;
    Q_EMIT changed();
}

bool EnvelopePointSelectionModel::apply(const std::function<bool(EnvelopePointSelection&)>& operation,
                                      bool coordinates, const std::function<void(Vertex2)>& install) {
    if (!m_curve) {
        return false;
    }
    const auto sequence = m_selection.pointerFeedback().sequence + 1;
    const QPointer<EnvelopePointSelectionModel> alive(this);
    const bool accepted = m_session.withEnvelopeInput(operation);
    if (!alive) {
        return accepted;
    }
    const auto pointer = m_selection.pointerFeedback();
    if (accepted && install && pointer.admitted && pointer.sequence == sequence) {
        install(pointer.world);
        if (!alive) {
            return accepted;
        }
    }
    const auto message = pointFeedbackMessage(pointer, sequence, coordinates,
            [&] { return m_selection.pointerCoordinates(pointer); });
    publish();
    if (alive && message && message->matches(m_selection.pointerFeedback())) {
        Q_EMIT feedback(message->text, message->priority, message->hints);
    }
    return accepted;
}

NumericCurveSource* EnvelopePointSelectionModel::curveSource() const {
    return m_curve ? m_curve->source() : nullptr;
}

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> EnvelopePointSelectionModel::captureView(
        const PointInteractionContext& context) {
    if (!valid()) {
        return std::nullopt;
    }
    const auto curve = m_curve;
    const auto sequence = m_selection.pointerFeedback().sequence + 1;
    const QPointer<EnvelopePointSelectionModel> alive(this);
    std::optional<MeshLibrary::LayerTarget> target;
    const bool accepted = apply([&](auto& selection) {
        target = selection.captureViewTarget(context);
        return target.has_value();
    });
    if (!alive || !accepted || !curve || m_curve != curve || !target
            || m_selection.pointerFeedback().sequence != sequence || !viewTargetCurrent(*target)) {
        return std::nullopt;
    }
    return std::make_pair(*target, m_selection.pointerFeedback().world);
}

bool EnvelopePointSelectionModel::viewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return m_curve && m_curve->isSettled() && m_selection.isViewTargetCurrent(target);
}

bool EnvelopePointSelectionModel::updateView(const PointInteractionContext& context,
        const MeshLibrary::LayerTarget& target, const std::function<void(Vertex2)>& install) {
    return valid() && apply([&](auto& selection) { return selection.viewPointer(context, target); }, true, install);
}

void EnvelopePointSelectionModel::directViewChanged(const PointInteractionContext& context) {
    m_selection.directViewChanged(context);
    publish();
}

void EnvelopePointSelectionModel::notifyingViewChanged(const PointInteractionContext& context) {
    m_selection.notifyingViewChanged(context);
    publish();
}

bool EnvelopePointSelectionModel::completeViewRelease() {
    return valid() && apply([](auto& selection) { return selection.completeViewRelease(); });
}

bool EnvelopePointSelectionModel::hover(const PointInteractionContext& context) {
    return valid() && apply([&](auto& selection) { return selection.hover(context); }, true);
}

void EnvelopePointSelectionModel::leave() {
    m_selection.leave();
    publish();
}

std::uint64_t EnvelopePointSelectionModel::pressToken(const PointInteractionContext& context) {
    if (!valid()) {
        return 0;
    }
    std::uint64_t token {};
    const QPointer<EnvelopePointSelectionModel> alive(this);
    apply([&](auto& selection) {
        token = selection.press(context, [alive](std::uint64_t accepted) {
            if (alive) {
                alive->m_inputToken = accepted;
            }
        });
        return token != 0;
    }, true);
    return alive && ownsInput(token) ? token : 0;
}

bool EnvelopePointSelectionModel::drag(const PointInteractionContext& context, std::uint64_t token) {
    return ownsInput(token) && apply([&](auto& selection) { return selection.drag(context, token); }, true);
}

bool EnvelopePointSelectionModel::release(const PointInteractionContext& context, std::uint64_t token) {
    if (!ownsInput(token)) {
        return false;
    }
    m_inputToken = 0;
    return apply([&](auto& selection) { return selection.release(context, token); });
}

bool EnvelopePointSelectionModel::finishInput(std::uint64_t token) {
    return ownsInput(token) && finishOwnedInput();
}

bool EnvelopePointSelectionModel::cancelPress(std::uint64_t token) {
    return finishInput(token);
}

bool EnvelopePointSelectionModel::deselectAll() {
    return apply([](auto& selection) { return selection.deselectAll(); });
}

bool EnvelopePointSelectionModel::eraseSelected() {
    return apply([](auto& selection) { return selection.eraseSelected(); });
}

int EnvelopePointSelectionModel::tool() const { return m_session.authoringTool(); }

bool EnvelopePointSelectionModel::selectTool(int tool) {
    const QPointer<EnvelopePointSelectionModel> alive(this);
    const bool changed = m_session.selectAuthoringTool(tool);
    if (alive) {
        m_selection.refreshFacts();
        publish();
    }
    return changed;
}

qulonglong EnvelopePointSelectionModel::captureTarget() {
    return m_markersAvailable && m_curve && m_curve->isSettled() ? m_selection.captureMarker() : 0;
}

bool EnvelopePointSelectionModel::toggleMarker(qulonglong target, bool loop) {
    return valid() && apply([&](auto& selection) {
        return selection.toggleMarker(target, loop ? EnvelopePointSelection::Marker::Loop
                                                  : EnvelopePointSelection::Marker::Sustain);
    });
}

bool EnvelopePointSelectionModel::ownsInput(std::uint64_t token) const {
    return token != 0 && token == m_inputToken && m_selection.ownsInput(token);
}

bool EnvelopePointSelectionModel::finishOwnedInput(bool notify) {
    if (!ownsInput(m_inputToken)) {
        m_inputToken = 0;
        return false;
    }
    m_inputToken = 0;
    const QPointer<EnvelopePointSelectionModel> alive(this);
    const bool accepted = m_session.withEnvelopeInput([](auto& selection) { return selection.finishInput(); });
    if (alive && notify) {
        publish();
    }
    return accepted;
}

int EnvelopePointSelectionModel::inputCursor(bool middle) const {
    return middle ? static_cast<int>(SelectionCursorPresentation::Kind::DraggingHand) : cursorKind();
}

void EnvelopePointSelectionModel::inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (viewed != nullptr && viewed == curveSource()) {
        hover(context);
    }
}

std::uint64_t EnvelopePointSelectionModel::inputPress(const PointInteractionContext& context,
                                                     const NumericCurveSource* viewed) {
    return viewed != nullptr && viewed == curveSource() ? pressToken(context) : 0;
}

bool EnvelopePointSelectionModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const {
    return token != 0 && token == pressedToken() && (valid() || editing())
            && viewed != nullptr && viewed == curveSource();
}

bool EnvelopePointSelectionModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                                            const NumericCurveSource* viewed) {
    return !editing() || (context && viewed != nullptr && viewed == curveSource() && drag(*context, token));
}

void EnvelopePointSelectionModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
                                              const NumericCurveSource* viewed) {
    if (viewed == nullptr || viewed != curveSource()) {
        finishInput(token);
        return;
    }
    auto released = context;
    released.pointer.leftButtonDown = false;
    released.pointer.rightButtonDown = false;
    released.pointer.middleButtonDown = false;
    released.pointer.modifiers = released.pointer.modifiers.withoutMouseButtons();
    release(released, token);
}

void EnvelopePointSelectionModel::inputFinish(std::uint64_t token) { finishInput(token); }
void EnvelopePointSelectionModel::inputViewReleased() { completeViewRelease(); }

}
