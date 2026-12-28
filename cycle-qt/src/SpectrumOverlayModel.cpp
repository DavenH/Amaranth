#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Util/CycleEnums.h>

#include "SpectrumOverlayModel.h"
#include "GraphicProductsModel.h"
#include "Spectrum2DModel.h"
#include "WaveformViewportModel.h"
#include "presentation/PointInputAdapter.h"
#include "domain/SurfaceAuthoring.h"

namespace CycleQt {
namespace {

class SpectralDepthPublication final : public DepthLineSource {
public:
    explicit SpectralDepthPublication(SpectrumOverlayModel& owner) : owner(owner) {
        connect(&owner, &PointOverlaySource::changed, this, &DepthLineSource::changed);
    }

    std::shared_ptr<const DepthLinePresentation::Prepared> preparedDepthLines() const override {
        return owner.preparedDepthLines();
    }
    State presentationState() const override { return owner.depthState(); }

private:
    SpectrumOverlayModel& owner;
};

}

SpectrumOverlayModel::SpectrumOverlayModel(CycleEngineBootstrap& engine, PresetSession& session,
                                         Spectrum2DModel& raw, GraphicProductsModel& products, QObject* parent) :
        PointOverlaySource (parent)
    ,   m_session          (session)
    ,   m_domain           (session.spectrumPoints())
    ,   m_surfaces         (session.surfaces())
    ,   m_settings         (engine.repository().get<Settings>("Settings"))
    ,   m_depthSource      (std::make_unique<SpectralDepthPublication>(*this))
    ,   m_raw              (&raw)
    ,   m_products         (&products) {
    setObjectName(QStringLiteral("spectrumOverlayModel"));
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const auto& round) { prepareCompleted(round); },
            [this](const auto& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
    connect(&raw, &Spectrum2DModel::preparationInvalidated, this, &SpectrumOverlayModel::awaitPrepared);
    connect(&raw, &Spectrum2DModel::preparationSettled, this, &SpectrumOverlayModel::queueRefresh);
    connect(&raw, &Spectrum2DModel::changed, this, &SpectrumOverlayModel::queueRefresh);
    connect(&products, &GraphicProductsModel::preparationSettled, this, &SpectrumOverlayModel::queueRefresh);
    connect(&raw, &QObject::destroyed, this, [this] {
        m_raw = nullptr;
        retire();
    });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_products = nullptr;
        retire();
    });
    m_subscription = session.subscribe(*this);
    publish();
    queueRefresh();
}

SpectrumOverlayModel::~SpectrumOverlayModel() {
    m_completionSubscription.reset();
    m_subscription.reset();
    if (m_raw) {
        disconnect(m_raw, nullptr, this, nullptr);
    }
    if (m_products) {
        disconnect(m_products, nullptr, this, nullptr);
    }
    finishOwnedInput(m_inputToken, false);
}

NumericCurveSource* SpectrumOverlayModel::curveSource() const { return m_raw ? m_raw->source() : nullptr; }

DepthLineSource::State SpectrumOverlayModel::depthState() const {
    return { m_state.depthLines != nullptr, m_state.pointSizeScale, 1.f };
}

bool SpectrumOverlayModel::isSettled() const {
    return m_raw && m_products && !m_refreshQueued && m_raw->isSettled() && m_products->isSettled()
            && m_rawRevision == m_raw->preparationRevision();
}

int SpectrumOverlayModel::tool() const {
    return m_settings.getGlobalSettingValue(AppSettings::Tool);
}

bool SpectrumOverlayModel::selectTool(int tool) {
    if (!m_raw) {
        return false;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    const bool changed = m_session.selectAuthoringTool(tool);
    if (alive) {
        publish();
    }
    return changed;
}

void SpectrumOverlayModel::awaitPrepared() {
    m_domain.awaitPrepared();
    publish();
}

void SpectrumOverlayModel::retire() {
    m_preparedRound.reset();
    m_preparedState.reset();
    m_preparedInputGeometry.reset();
    m_inputToken = 0;
    m_rawRevision = 0;
    const QPointer<SpectrumOverlayModel> alive(this);
    m_domain.retire();
    if (alive) {
        publish();
    }
}

void SpectrumOverlayModel::sessionChanged(unsigned changes) {
    if (changes != 0 && (changes & ~(PresetSession::EditStateChanged | PresetSession::SelectionChanged)) == 0) {
        publish();
        return;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_inputToken = 0;
        m_rawRevision = 0;
        publish();
        if (!alive) {
            return;
        }
    }
    if ((changes & PresetSession::SpectrumDomainChanged) != 0) {
        retire();
        if (!alive) {
            return;
        }
    }
    if ((changes & PresetSession::EnvelopeGraphicGlobalChanged) != 0) {
        m_domain.envelopePublished(-1, true);
    }
    if ((changes & (PresetSession::EnvelopeGraphicChanged | PresetSession::EnvelopeActivationChanged)) != 0) {
        m_domain.envelopePublished(m_settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup), false);
    }
    queueRefresh();
}

void SpectrumOverlayModel::vertexDisplayChanged() {
    m_domain.refreshPresentationMetadata();
    publish();
}

void SpectrumOverlayModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == LayerGroups::GroupGuideCurve) {
        m_domain.guidePublished(change.target, change.bindingPrepared
                || change.graphics != PresetSession::SourceLayerRefresh::Graphics::None,
                change.graphics == PresetSession::SourceLayerRefresh::Graphics::Global);
    }
    queueRefresh();
}

void SpectrumOverlayModel::queueRefresh() {
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        const QPointer<SpectrumOverlayModel> alive(this);
        m_domain.flushPending();
        if (alive) {
            refresh();
        }
    }, Qt::QueuedConnection);
}

void SpectrumOverlayModel::refresh() {
    if (!m_raw || !m_products || !m_raw->isSettled() || !m_products->isSettled()) {
        return;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    const auto raw = m_raw;
    const auto products = m_products;
    const auto round = products->completedPublication();
    const auto revision = raw->preparationRevision();
    const auto publication = raw->preparedPublication();
    const auto scratch = products->scratchPreparationRevision();
    const auto current = [alive, raw, products, round, revision] {
        return alive && raw && products && alive->m_raw == raw && alive->m_products == products
                && raw->isSettled() && products->isSettled() && products->isCurrentRound(round)
                && raw->preparationRevision() == revision;
    };
    m_domain.adoptPrepared({ publication, revision, scratch }, current);
    if (current()) {
        m_rawRevision = revision;
        m_preparedState.reset();
        m_preparedRound.reset();
        m_preparedInputGeometry.reset();
        publish();
    }
}

void SpectrumOverlayModel::publish() {
    auto state = m_domain.product();
    if (m_preparedState && m_products && m_products->isCurrentRound(m_preparedRound)
            && state.geometry == m_preparedInputGeometry
            && state.geometryRevision <= m_preparedState->geometryRevision) {
        state.geometry = m_preparedState->geometry;
        if (state.selectionRevision > m_preparedState->selectionRevision && m_preparedState->selection) {
            auto selection = std::make_shared<PointOverlayPresentation::Selection>(*m_preparedState->selection);
            selection->selected = state.selection ? state.selection->selected : nullptr;
            state.selection = std::move(selection);
        } else {
            state.selection = m_preparedState->selection;
            state.selectionRevision = m_preparedState->selectionRevision;
        }
        state.depthLines = m_preparedState->depthLines;
        state.geometryRevision = m_preparedState->geometryRevision;
        state.depthRevision = m_preparedState->depthRevision;
        state.visible = state.geometry && m_domain.presentationVisible();
    } else {
        m_preparedState.reset();
        m_preparedRound.reset();
        m_preparedInputGeometry.reset();
    }
    install(state);
    notifyPending();
}

void SpectrumOverlayModel::prepareCompleted(const GraphicCompletion::Round& round) {
    if (!m_raw || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_preparedInputGeometry = m_domain.product().geometry;
    m_preparedState = m_domain.preparePresentation({ m_raw->preparedPublication(), m_raw->preparationRevision(),
            round->envelopeRevisions[LayerGroups::GroupScratch] });
    m_preparedRound = round;
    install(*m_preparedState);
}

void SpectrumOverlayModel::publishCompleted(const GraphicCompletion::Round& round) {
    if (m_products && m_products->isCurrentRound(round) && m_preparedRound == round) {
        notifyPending();
    }
}

void SpectrumOverlayModel::install(const SpectrumPointSelection::Product& state) {
    if (!m_domain.ownsInput(m_inputToken)) {
        m_inputToken = 0;
    }
    if (m_product && m_state.publicationRevision == state.publicationRevision
            && m_state.geometry == state.geometry && m_state.selection == state.selection
            && m_state.depthLines == state.depthLines && m_state.visible == state.visible) {
        return;
    }
    auto product = std::make_shared<PointOverlayProduct>();
    product->geometry = state.geometry;
    product->selection = state.selection;
    product->selectionOverlay = state.selectionOverlay;
    product->pencilPath = state.pencilPath;
    product->geometryRevision = state.geometryRevision;
    product->selectionRevision = state.selectionRevision;
    product->visible = state.visible;
    product->pointSizeScale = state.pointSizeScale;
    m_state = state;
    m_product = std::move(product);
    m_notificationPending = true;
}

void SpectrumOverlayModel::notifyPending() {
    if (std::exchange(m_notificationPending, false)) {
        Q_EMIT changed();
    }
}

void SpectrumOverlayModel::updatePointer(WaveformViewportModel* viewport, qreal x, qreal y, bool inside) {
    if (!inside) {
        leave();
        return;
    }
    if (const auto context = pointInputContext(viewport, { x, y }, Qt::NoButton, Qt::NoModifier)) {
        inputHover(*context, viewport->source());
    }
}

int SpectrumOverlayModel::inputCursor(bool) const { return cursorKind(); }

void SpectrumOverlayModel::inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (m_raw && m_products && viewed == curveSource()) {
        m_surfaces.hoverCurve(SurfaceAuthoring::Panel::Spectrum, context);
        publish();
    }
}

void SpectrumOverlayModel::leave() {
    m_domain.leave();
    publish();
}

std::uint64_t SpectrumOverlayModel::inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (!m_raw || !m_products || viewed != curveSource()) {
        return 0;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    const auto token = m_domain.press(context, [alive](std::uint64_t accepted) {
        if (alive) {
            alive->m_inputToken = accepted;
        }
    });
    if (!alive) {
        return 0;
    }
    publish();
    return alive && inputCaptureCurrent(token, viewed) ? token : 0;
}

bool SpectrumOverlayModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const {
    return token != 0 && token == m_inputToken && m_raw && m_products && viewed == curveSource()
            && m_domain.ownsInput(token);
}

bool SpectrumOverlayModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                                    const NumericCurveSource* viewed) {
    if (!context || !inputCaptureCurrent(token, viewed)) {
        return false;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    const bool moved = m_domain.move(*context, token);
    if (alive) {
        publish();
        if (alive && m_domain.hasPendingUpdates()) {
            queueRefresh();
        }
    }
    return alive && moved && inputCaptureCurrent(token, viewed);
}

void SpectrumOverlayModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
                                       const NumericCurveSource* viewed) {
    if (!inputCaptureCurrent(token, viewed)) {
        return;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    m_domain.release(context, token);
    if (alive) {
        if (m_inputToken == token) {
            m_inputToken = 0;
        }
        publish();
        if (alive && m_domain.hasPendingUpdates()) {
            queueRefresh();
        }
    }
}

bool SpectrumOverlayModel::finishOwnedInput(std::uint64_t token, bool notify) {
    if (token == 0 || token != m_inputToken) {
        return false;
    }
    m_inputToken = 0;
    const QPointer<SpectrumOverlayModel> alive(this);
    const bool finished = m_domain.finishInput(token);
    if (alive && notify) {
        publish();
    }
    return finished;
}

void SpectrumOverlayModel::inputFinish(std::uint64_t token) { finishOwnedInput(token); }

bool SpectrumOverlayModel::eraseSelected() {
    if (!m_raw || !m_products || (m_domain.product().pressed && !m_domain.ownsInput(m_inputToken))) {
        return false;
    }
    const QPointer<SpectrumOverlayModel> alive(this);
    const bool accepted = m_domain.eraseSelected();
    if (alive) {
        publish();
        if (alive && m_domain.hasPendingUpdates()) {
            queueRefresh();
        }
    }
    return accepted;
}

// This bounded selection target has no middle-view capture or view mutation.
std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> SpectrumOverlayModel::captureView(const PointInteractionContext&) {
    return std::nullopt;
}
bool SpectrumOverlayModel::viewTargetCurrent(const MeshLibrary::LayerTarget&) const { return false; }
bool SpectrumOverlayModel::updateView(const PointInteractionContext&, const MeshLibrary::LayerTarget&,
                                     const std::function<void(Vertex2)>&) { return false; }
void SpectrumOverlayModel::directViewChanged(const PointInteractionContext& context) {
    updateSelectionView(context, false);
}

void SpectrumOverlayModel::updateSelectionView(const PointInteractionContext& context, bool notifying) {
    m_surfaces.setCurveView(SurfaceAuthoring::Panel::Spectrum,
            { context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    m_domain.viewChanged(context, notifying);
    publish();
}

void SpectrumOverlayModel::notifyingViewChanged(const PointInteractionContext& context) {
    updateSelectionView(context, true);
}

void SpectrumOverlayModel::surfaceAuthoringChanged(unsigned repaints) {
    if ((repaints & SurfaceAuthoring::SpectrumCurve) != 0) {
        publish();
    }
}
void SpectrumOverlayModel::inputViewReleased() {}

}
