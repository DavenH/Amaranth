#include <App/CycleLayerGroups.h>
#include <UI/Presentation/GuideCurvePresentation.h>

#include "GuidePointEditorModel.h"
#include "PointFeedbackMessage.h"
#include "GuideCurveModel.h"

namespace CycleQt {

GuidePointEditorModel::GuidePointEditorModel(PresetSession& session, GuideCurveModel& curve, QObject* parent) :
        PointOverlaySource (parent)
    ,   m_session          (session)
    ,   m_editor           (session.guidePoints())
    ,   m_curve            (&curve) {
    setObjectName(QStringLiteral("guidePointEditorModel"));
    m_subscription = session.subscribe(*this);
    connect(&curve, &GuideCurveModel::changed, this, &GuidePointEditorModel::refresh);
    connect(&curve, &QObject::destroyed, this, [this] {
        m_curve = nullptr;
        QPointer<GuidePointEditorModel> alive(this);
        cancelOwnedInput();
        if (alive) {
            publish();
        }
    });
    refresh();
}

GuidePointEditorModel::~GuidePointEditorModel() {
    m_subscription.reset();
    if (m_curve) {
        disconnect(m_curve, nullptr, this, nullptr);
    }
    cancelOwnedInput(false);
}

NumericCurveSource* GuidePointEditorModel::curveSource() const {
    return m_curve ? m_curve->source() : nullptr;
}

qulonglong GuidePointEditorModel::geometryRevision() const {
    return m_product ? m_product->geometryRevision : 0;
}

qulonglong GuidePointEditorModel::selectionRevision() const {
    return m_product ? m_product->selectionRevision : 0;
}

bool GuidePointEditorModel::apply(const std::function<bool()>& operation, bool coordinates,
                                     const std::function<void(Vertex2)>& install) {
    if (!m_curve) {
        return false;
    }
    const auto curve = m_curve;
    const auto sequence = m_editor.pointerFeedback().sequence + 1;
    QPointer<GuidePointEditorModel> alive(this);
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
    const auto message = pointFeedbackMessage(pointer, sequence, coordinates, [&] {
        return GuideCurvePresentation::pointerCoordinates(pointer.world.x, pointer.world.y, m_editor.pointerPadding());
    });
    publish();
    if (alive && curve && m_curve == curve && message && message->matches(m_editor.pointerFeedback())) {
        Q_EMIT feedback(message->text, message->priority, message->hints);
    }
    return accepted;
}

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> GuidePointEditorModel::captureView(
        const PointInteractionContext& context) {
    if (!m_curve) {
        return std::nullopt;
    }
    const auto curve = m_curve;
    const auto sequence = m_editor.pointerFeedback().sequence + 1;
    const QPointer<GuidePointEditorModel> alive(this);
    const auto target = m_editor.captureViewTarget(context);
    if (!alive || !curve || !target || m_curve != curve || m_editor.pointerFeedback().sequence != sequence
            || !m_editor.isViewTargetCurrent(*target)) {
        return std::nullopt;
    }
    return std::make_pair(*target, m_editor.pointerFeedback().world);
}

bool GuidePointEditorModel::viewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return m_curve && m_editor.isViewTargetCurrent(target);
}

bool GuidePointEditorModel::updateView(const PointInteractionContext& context,
        const MeshLibrary::LayerTarget& target, const std::function<void(Vertex2)>& install) {
    return apply([&] { return m_editor.viewPointer(context, target); }, true, install);
}

void GuidePointEditorModel::directViewChanged(const PointInteractionContext& context) {
    m_editor.directViewChanged(context);
    publish();
}

void GuidePointEditorModel::notifyingViewChanged(const PointInteractionContext& context) {
    m_editor.notifyingViewChanged(context);
    publish();
}

bool GuidePointEditorModel::hover(const GuidePointEditor::Context& context) {
    return apply([&] { return m_editor.hover(context); }, true);
}

std::uint64_t GuidePointEditorModel::pressToken(const GuidePointEditor::Context& context) {
    if (!m_curve) {
        return 0;
    }
    QPointer<GuidePointEditorModel> alive(this);
    const auto token = m_editor.press(context, [alive](std::uint64_t accepted) {
        if (alive) {
            alive->m_inputToken = accepted;
            if (!alive->m_curve) {
                alive->cancelOwnedInput(false);
            }
        }
    });
    if (!alive) {
        return 0;
    }
    if (token != 0) {
        const auto state = m_editor.product();
        if (state.editing && state.gestureToken == token) {
            m_inputToken = token;
        }
    }
    publish();
    return alive && ownsInput(token) ? token : 0;
}

bool GuidePointEditorModel::drag(const GuidePointEditor::Context& context, std::uint64_t token) {
    if (!ownsInput(token)) {
        return false;
    }
    return apply([&] { return m_editor.drag(context); }, true);
}

bool GuidePointEditorModel::release(const GuidePointEditor::Context& context, std::uint64_t token) {
    if (!ownsInput(token)) {
        if (m_inputToken == token) {
            m_inputToken = 0;
        }
        return false;
    }
    m_inputToken = 0;
    return apply([&] { return m_editor.release(context); });
}

bool GuidePointEditorModel::cancel(std::uint64_t token) {
    return token != 0 && token == m_inputToken && cancelOwnedInput();
}

bool GuidePointEditorModel::escape(std::uint64_t token) {
    if (!m_curve || (token != 0 ? !ownsInput(token) : m_editor.editing())) {
        return false;
    }
    QPointer<GuidePointEditorModel> alive(this);
    const bool accepted = m_editor.escape();
    if (alive) {
        publish();
    }
    return accepted;
}

bool GuidePointEditorModel::deselectAll(std::uint64_t token) {
    if (!m_curve || (token != 0 ? !ownsInput(token) : m_editor.editing())) {
        return false;
    }
    QPointer<GuidePointEditorModel> alive(this);
    const bool accepted = m_editor.deselectAll();
    if (alive) {
        publish();
    }
    return accepted;
}

bool GuidePointEditorModel::eraseSelected() {
    if (!m_curve || (m_editor.editing() && !ownsInput(m_inputToken))) {
        return false;
    }
    QPointer<GuidePointEditorModel> alive(this);
    const bool accepted = m_editor.eraseSelected();
    if (alive) {
        publish();
    }
    return accepted;
}

bool GuidePointEditorModel::selectTool(int tool) {
    if (!m_curve) {
        return false;
    }
    QPointer<GuidePointEditorModel> alive(this);
    const bool accepted = m_session.selectAuthoringTool(tool);
    if (alive) {
        publish();
    }
    return accepted;
}

bool GuidePointEditorModel::cancelOwnedInput(bool notify) {
    if (!ownsInput(m_inputToken)) {
        m_inputToken = 0;
        return false;
    }
    m_inputToken = 0;
    QPointer<GuidePointEditorModel> alive(this);
    const bool accepted = m_editor.cancel();
    if (alive && notify) {
        publish();
    }
    return accepted;
}

void GuidePointEditorModel::leave() {
    QPointer<GuidePointEditorModel> alive(this);
    m_editor.leave();
    if (alive) {
        publish();
    }
}

void GuidePointEditorModel::refreshPresentationMetadata() {
    refresh();
}

void GuidePointEditorModel::sessionChanged(unsigned) {
    refresh();
}

void GuidePointEditorModel::vertexDisplayChanged() {
    m_editor.refreshPresentationMetadata();
    publish();
}

void GuidePointEditorModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == LayerGroups::GroupGuideCurve) {
        refresh();
    }
}

void GuidePointEditorModel::guideInputRetiring(const MeshLibrary::LayerTarget&) {
    publish();
}

void GuidePointEditorModel::refresh() {
    QPointer<GuidePointEditorModel> alive(this);
    m_editor.refresh();
    if (alive) {
        publish();
    }
}

void GuidePointEditorModel::publish() {
    const auto state = m_editor.product();
    if (state.gestureToken != m_inputToken || !state.editing) {
        m_inputToken = 0;
    }
    auto product = std::make_shared<PointOverlayProduct>();
    if (m_curve) {
        product->geometry = state.geometry;
        product->selection = state.selection;
        product->selectionOverlay = state.selectionOverlay;
        product->pencilPath = state.pencilPath;
        product->geometryRevision = state.geometryRevision;
        product->selectionRevision = state.selectionRevision;
        product->visible = state.visible;
        product->pointSizeScale = state.pointSizeScale;
        product->interceptScale = state.interceptScale;
    }
    m_valid = m_curve && state.valid;
    m_editing = m_curve && state.editing;
    m_nearCurve = m_curve && state.nearCurve;
    m_outlineWidth = m_curve ? state.outlineWidth : 1.f;
    m_cursorKind = m_curve ? state.cursorKind : SelectionCursorPresentation::Kind::Cross;
    m_tool = m_curve ? state.tool : 0;
    m_product = std::move(product);
    Q_EMIT changed();
}

bool GuidePointEditorModel::ownsInput(std::uint64_t token) const {
    if (token == 0 || token != m_inputToken) {
        return false;
    }
    const auto state = m_editor.product();
    return state.editing && state.gestureToken == token;
}

int GuidePointEditorModel::inputCursor(bool) const {
    return cursorKind();
}

void GuidePointEditorModel::inputHover(const PointInteractionContext& context, const NumericCurveSource*) {
    hover(context);
}

std::uint64_t GuidePointEditorModel::inputPress(const PointInteractionContext& context, const NumericCurveSource*) {
    return pressToken(context);
}

bool GuidePointEditorModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource*) const {
    // Guide retains physical capture while its semantic model rejects stale or clamped movement.
    return token != 0;
}

bool GuidePointEditorModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                                  const NumericCurveSource*) {
    if (context) {
        drag(*context, token);
    }
    return true;
}

void GuidePointEditorModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
                                     const NumericCurveSource*) {
    release(context, token);
}

void GuidePointEditorModel::inputFinish(std::uint64_t token) { cancel(token); }
void GuidePointEditorModel::inputViewReleased() {}

}
