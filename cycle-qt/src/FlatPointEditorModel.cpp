#include <utility>

#include <QMetaObject>

#include "FlatPointEditorModel.h"
#include "PointFeedbackMessage.h"
#include "NumericCurveSource.h"

namespace CycleQt {

FlatPointEditorModel::FlatPointEditorModel(PresetSession& session, FlatPointEditor& editor, int group,
        QObject& curveOwner, NumericCurveSource& curveSource, CoordinateFormatter coordinates,
        OrdinaryRefresh refresh, QObject* parent) :
        PointOverlaySource (parent)
    ,   m_editor           (editor)
    ,   m_group            (group)
    ,   m_curveOwner       (&curveOwner)
    ,   m_curveSource      (&curveSource)
    ,   m_coordinates      (std::move(coordinates))
    ,   m_refresh          (std::move(refresh)) {
    m_subscription = session.subscribe(*this);
    connect(&curveOwner, &QObject::destroyed, this, [this] { retireCurve(); });
    connect(&curveSource, &QObject::destroyed, this, [this] { retireCurve(); });
}

FlatPointEditorModel::~FlatPointEditorModel() {
    disconnectCurve();
    finishOwnedInput(false);
}

void FlatPointEditorModel::disconnectCurve() {
    m_subscription.reset();
    if (m_curveSource) {
        disconnect(m_curveSource, nullptr, this, nullptr);
    }
    if (m_curveOwner) {
        disconnect(m_curveOwner, nullptr, this, nullptr);
    }
}

void FlatPointEditorModel::retireCurve() {
    if (m_curveRetired) {
        return;
    }
    m_curveRetired = true;
    disconnectCurve();
    m_curveOwner = nullptr;
    m_curveSource = nullptr;
    const QPointer<FlatPointEditorModel> alive(this);
    finishOwnedInput(false);
    if (alive) {
        publish();
    }
}

NumericCurveSource* FlatPointEditorModel::curveSource() const {
    return m_curveOwner && m_curveSource ? m_curveSource.data() : nullptr;
}

// Own the operation while its callbacks can destroy the model or caller.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool FlatPointEditorModel::apply(std::function<bool()> operation, bool coordinates) {
    const auto owner = m_curveOwner;
    const auto source = m_curveSource;
    if (!owner || !source) {
        return false;
    }
    const auto formatter = m_coordinates;
    const auto sequence = m_editor.pointerFeedback().sequence + 1;
    const QPointer<FlatPointEditorModel> alive(this);
    const bool accepted = operation();
    if (!alive || !owner || !source || m_curveOwner != owner || m_curveSource != source) {
        return accepted;
    }
    const auto pointer = m_editor.pointerFeedback();
    const auto message = pointFeedbackMessage(pointer, sequence, coordinates && bool(formatter), [&] {
        return formatter(pointer);
    });
    if (!alive || !owner || !source || m_curveOwner != owner || m_curveSource != source) {
        return accepted;
    }
    publish();
    if (alive && owner && source && m_curveOwner == owner && m_curveSource == source
            && message && message->matches(m_editor.pointerFeedback())) {
        Q_EMIT feedback(message->text, message->priority, message->hints);
    }
    return accepted;
}

void FlatPointEditorModel::refresh() {
    const auto owner = m_curveOwner;
    const auto source = m_curveSource;
    if (!owner || !source || !m_refresh) {
        return;
    }
    const auto refreshing = m_refresh;
    const QPointer<FlatPointEditorModel> alive(this);
    const bool ready = refreshing();
    if (alive && owner && source && m_curveOwner == owner && m_curveSource == source && ready) {
        publish();
    }
}

void FlatPointEditorModel::sessionChanged(unsigned) {
    refresh();
}

void FlatPointEditorModel::vertexDisplayChanged() {
    apply([&] {
        m_editor.refreshPresentationMetadata();
        return true;
    });
}

void FlatPointEditorModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == m_group) {
        refresh();
    }
}

FlatPointEditorModel::PaintReceipt FlatPointEditorModel::installPaint(FlatPointEditor::Product state) {
    m_state = std::move(state);
    auto product = std::make_shared<PointOverlayProduct>();
    if (curveSource() != nullptr) {
        product->geometry = m_state.geometry;
        product->selection = m_state.selection;
        product->selectionOverlay = m_state.selectionOverlay;
        product->pencilPath = m_state.pencilPath;
        product->geometryRevision = m_state.geometryRevision;
        product->selectionRevision = m_state.selectionRevision;
        product->visible = m_state.visible;
        product->pointSizeScale = m_state.pointSizeScale;
        product->interceptScale = m_state.interceptScale;
    }
    m_product = std::move(product);
    return { ++m_paintRevision, m_product };
}

// Own the receipt across observers that can replace or destroy its caller.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool FlatPointEditorModel::notifyPaint(PaintReceipt receipt) {
    if (receipt.revision != m_paintRevision || receipt.product != m_product) {
        return false;
    }
    const QPointer<FlatPointEditorModel> alive(this);
    Q_EMIT changed();
    return alive && receipt.revision == m_paintRevision && receipt.product == m_product;
}

void FlatPointEditorModel::publish() {
    const auto receipt = installPaint(m_editor.product());
    if (!m_editor.ownsInput(m_inputToken)) {
        m_inputToken = 0;
    }
    queuePending();
    notifyPaint(receipt);
}

void FlatPointEditorModel::queuePending() {
    if (curveSource() == nullptr || m_flushQueued || !m_editor.hasPendingUpdates()) {
        return;
    }
    m_flushQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_flushQueued = false;
        if (curveSource() == nullptr) {
            return;
        }
        const QPointer<FlatPointEditorModel> alive(this);
        m_editor.flushPending();
        if (alive) {
            refresh();
        }
    }, Qt::QueuedConnection);
}

void FlatPointEditorModel::finishOwnedInput(bool notify) {
    const auto token = std::exchange(m_inputToken, 0);
    const QPointer<FlatPointEditorModel> alive(this);
    m_editor.finishOwnedInput(token);
    if (alive && notify) {
        publish();
    }
}

void FlatPointEditorModel::inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (viewed == curveSource()) {
        apply([&] { return m_editor.hover(context); }, true);
    }
}

void FlatPointEditorModel::leave() {
    const QPointer<FlatPointEditorModel> alive(this);
    m_editor.leave();
    if (alive) {
        publish();
    }
}

std::uint64_t FlatPointEditorModel::inputPress(const PointInteractionContext& context,
                                          const NumericCurveSource* viewed) {
    if (curveSource() == nullptr || viewed != curveSource()) {
        return 0;
    }
    const QPointer<FlatPointEditorModel> alive(this);
    const auto token = m_editor.press(context, [alive](std::uint64_t accepted) {
        if (alive) {
            alive->m_inputToken = accepted;
            if (alive->curveSource() == nullptr) {
                alive->finishOwnedInput(false);
            }
        }
    });
    if (!alive) {
        return 0;
    }
    publish();
    return alive && inputCaptureCurrent(token, viewed) ? token : 0;
}

bool FlatPointEditorModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const {
    return curveSource() != nullptr && viewed == curveSource() && token != 0
            && token == m_inputToken && m_editor.ownsInput(token);
}

bool FlatPointEditorModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                                      const NumericCurveSource* viewed) {
    if (!inputCaptureCurrent(token, viewed)) {
        return false;
    }
    const QPointer<FlatPointEditorModel> alive(this);
    if (context) {
        apply([&] { return m_editor.drag(*context); }, true);
    }
    return alive && inputCaptureCurrent(token, viewed);
}

void FlatPointEditorModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
                                          const NumericCurveSource* viewed) {
    if (!inputCaptureCurrent(token, viewed)) {
        inputFinish(token);
        return;
    }
    m_inputToken = 0;
    apply([&] { return m_editor.release(context); });
}

void FlatPointEditorModel::inputFinish(std::uint64_t token) {
    if (token != 0 && token == m_inputToken) {
        finishOwnedInput();
    }
}

bool FlatPointEditorModel::eraseSelected() {
    if (curveSource() == nullptr || (m_editor.product().editing && !m_editor.ownsInput(m_inputToken))) {
        return false;
    }
    return apply([&] { return m_editor.eraseSelected(); });
}

void FlatPointEditorModel::directViewChanged(const PointInteractionContext& context) {
    apply([&] {
        m_editor.directViewChanged(context);
        return true;
    });
}

void FlatPointEditorModel::notifyingViewChanged(const PointInteractionContext& context) {
    apply([&] {
        m_editor.notifyingViewChanged(context);
        return true;
    });
}

}
