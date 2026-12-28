#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <Inter/AxeToolInteraction.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>

#include "EnvelopeSurfaceOverlayModel.h"
#include "EnvelopeSurfaceModel.h"
#include "GraphicProductsModel.h"
#include "WaveformViewportModel.h"
#include "presentation/PointInputAdapter.h"
#include "domain/EnvelopeSurfaceAuthoring.h"

namespace CycleQt {

EnvelopeSurfaceOverlayModel::EnvelopeSurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session,
        EnvelopeSurfaceModel& numeric, GraphicProductsModel& products, QObject* parent) :
        SurfaceOverlaySource (parent)
    ,   m_session            (session)
    ,   m_library            (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_authoring          (session.envelopeSurfaceAuthoring())
    ,   m_numeric            (&numeric)
    ,   m_products           (&products) {
    setObjectName(QStringLiteral("envelopeSurfaceOverlayModel"));
    m_sessionSubscription = session.subscribe(*this);
    m_morphSubscription = engine.morphDocument().subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_products = nullptr;
        m_notice.reset();
        const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
        m_authoring.retire();
        if (!alive) {
            return;
        }
        m_inputToken = 0;
        m_changedPending |= std::exchange(m_valid, false);
        // Paint/navigation retain their last owning products after provider retirement.
        notify();
    });
    connect(&numeric, &QObject::destroyed, this, [this] {
        m_numeric = nullptr;
        m_viewSource = nullptr;
        m_inputToken = 0;
        const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
        m_authoring.retireInput();
        if (!alive) {
            return;
        }
        m_changedPending |= std::exchange(m_valid, false);
        notify();
    });
    queueRefresh();
}

EnvelopeSurfaceOverlayModel::~EnvelopeSurfaceOverlayModel() {
    m_completionSubscription.reset();
    m_meshSubscription.reset();
    m_morphSubscription.reset();
    m_sessionSubscription.reset();
    m_authoring.finishView();
    finishOwnedInput(m_inputToken, false);
}

void EnvelopeSurfaceOverlayModel::queueInputFlush() {
    if (m_flushQueued || !m_products) {
        return;
    }
    m_flushQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_flushQueued = false;
        m_authoring.flushPending();
    }, Qt::QueuedConnection);
}

void EnvelopeSurfaceOverlayModel::queueRefresh(bool prepare) {
    queueInputFlush();
    m_notice.reset();
    m_pending |= prepare;
    const bool lostBinding = !m_authoring.admitted();
    if (lostBinding) {
        install(false);
    }
    if (m_products) {
        m_products->requestAuthoredRefresh();
    }
    if (lostBinding) {
        notify();
    }
}

void EnvelopeSurfaceOverlayModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::EnvelopeChanged
            | PresetSession::EnvelopeGraphicChanged)) != 0) {
        m_authoring.awaitStorageChange();
        queueRefresh();
    } else if ((changes & PresetSession::SelectionChanged) != 0) {
        vertexInspectorChanged();
    }
}

void EnvelopeSurfaceOverlayModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == m_authoring.currentGroup() && m_library.isCurrentLayerTarget(change.target)) {
        const bool prepared = m_numeric && m_numeric->hasPreparedInput(change);
        if (change.selectedBindingChanged) {
            m_authoring.awaitStorageChange();
        } else if (!prepared) {
            m_authoring.awaitPrepared();
        }
        queueRefresh(!prepared);
    } else if (change.target.group == LayerGroups::GroupGuideCurve
            && change.target.generation == m_library.getLoadGeneration()
            && m_authoring.guideAffectsPaths(change.graphics == PresetSession::SourceLayerRefresh::Graphics::Global
                    ? -1 : change.target.layer)) {
        queueRefresh();
    }
}

void EnvelopeSurfaceOverlayModel::vertexInspectorChanged() {
    queueInputFlush();
    m_notice.reset();
    m_selectionPending = true;
    if (m_products && m_primary != Vertex::Time) {
        m_products->requestAuthoredRefresh();
    }
}

void EnvelopeSurfaceOverlayModel::vertexDisplayChanged() {
    if (m_products) {
        publish();
    }
}

void EnvelopeSurfaceOverlayModel::envelopeSurfaceChanged() { publish(); }

void EnvelopeSurfaceOverlayModel::morphChanged(const CycleMorphDocument::Change& change) {
    if (change.quietControl) {
        return;
    }
    const int primary = change.snapshot.primaryAxis;
    const unsigned secondary = primary == Vertex::Red ? CycleMorphDocument::Blue : CycleMorphDocument::Red;
    if (primary != m_primary || (change.touched & (CycleMorphDocument::Depths | secondary)) != 0) {
        queueRefresh();
    }
}

void EnvelopeSurfaceOverlayModel::layerChanged(int group, int, MeshLibrary::ChangeCause cause, int) {
    if (group == m_authoring.currentGroup() && cause != MeshLibrary::ChangeCause::ScratchRoute) {
        m_authoring.awaitStorageChange();
        queueRefresh();
    }
}

void EnvelopeSurfaceOverlayModel::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause) {
    if (group == m_authoring.currentGroup()) {
        m_authoring.awaitStorageChange();
        queueRefresh();
    }
}

void EnvelopeSurfaceOverlayModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    const bool visible = round->morph.primaryAxis != Vertex::Time;
    const bool prepare = visible && (m_pending || round->morphRefresh || m_primary != round->morph.primaryAxis);
    m_primary = round->morph.primaryAxis;
    if (prepare) {
        const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
        m_authoring.prepare(round->morph.primaryAxis);
        if (!alive || !m_products || !m_products->isCurrentRound(round)) {
            return;
        }
        m_pending = false;
        m_selectionPending = false;
    } else if (visible && std::exchange(m_selectionPending, false)) {
        m_authoring.refreshSelection(true);
    }
    install(visible);
    m_notice = round;
}

void EnvelopeSurfaceOverlayModel::publishCompleted(const Round& round) {
    if (m_notice != round || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_notice.reset();
    if (!m_authoring.admitted()) {
        install(false);
    }
    notify();
}

void EnvelopeSurfaceOverlayModel::install(bool visible) {
    const auto data = m_authoring.product();
    const bool current = m_authoring.admitted();
    SurfaceOverlayProduct surface { data.paths, data.pairCubes, -1, data.pointSizeScale,
                                   visible && current && data.visible, visible && current && data.tagsVisible };
    const auto selection = m_authoring.selection().selectionOverlay();
    const auto axe = m_authoring.axePreview();
    const bool overlayChanged = !m_points || !m_points->selectionOverlay
            || !(*m_points->selectionOverlay == selection);
    const bool surfaceChanged = !m_surface || !(*m_surface == surface);
    const bool pointsChanged = !m_points || m_points->geometry != data.geometry || m_points->selection != data.selection
            || m_points->visible != surface.visible || m_points->pointSizeScale != data.pointSizeScale || overlayChanged || m_points->axePreview != axe;
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const bool valid = m_products && sourceCurrent() && m_authoring.inputReady();
    if (!alive) {
        return;
    }
    const bool validChanged = std::exchange(m_valid, valid) != valid;
    const bool inputChanged = std::exchange(m_publishedInputToken, m_inputToken) != m_inputToken;
    const int cursor = inputCursor(false);
    const bool cursorChanged = std::exchange(m_cursor, cursor) != cursor;
    if (pointsChanged) {
        auto points = std::make_shared<PointOverlayProduct>();
        points->geometry = data.geometry;
        points->selection = data.selection;
        points->axePreview = axe;
        points->selectionOverlay = overlayChanged
                ? std::make_shared<const SelectionOverlayPresentation::State>(selection)
                : m_points->selectionOverlay;
        points->geometryRevision = data.geometryRevision;
        points->selectionRevision = data.selectionRevision;
        points->visible = surface.visible;
        points->pointSizeScale = data.pointSizeScale;
        m_points = std::move(points);
    }
    if (surfaceChanged) {
        m_surface = std::make_shared<const SurfaceOverlayProduct>(std::move(surface));
    }
    m_changedPending |= surfaceChanged || pointsChanged || validChanged || inputChanged || cursorChanged;
}

void EnvelopeSurfaceOverlayModel::notify() {
    if (std::exchange(m_changedPending, false)) {
        Q_EMIT changed();
    }
}

void EnvelopeSurfaceOverlayModel::setMouseOver(bool mouseOver) {
    if (!m_products) {
        return;
    }
    m_authoring.setMouseOver(mouseOver);
    publish();
}

const SurfacePointSelection& EnvelopeSurfaceOverlayModel::selection() const { return m_authoring.selection(); }

void EnvelopeSurfaceOverlayModel::publish() {
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    install(m_primary != Vertex::Time);
    if (alive) {
        notify();
    }
}

bool EnvelopeSurfaceOverlayModel::sourceCurrent() const {
    return m_numeric && m_viewSource && m_numeric->source() == m_viewSource;
}

bool EnvelopeSurfaceOverlayModel::eraseSelected() { return changeSelectedTopology(&EnvelopeSurfaceAuthoring::eraseSelected); }
bool EnvelopeSurfaceOverlayModel::connectSelected() { return changeSelectedTopology(&EnvelopeSurfaceAuthoring::connectSelected); }
bool EnvelopeSurfaceOverlayModel::extrudeSelected() { return changeSelectedTopology(&EnvelopeSurfaceAuthoring::extrudeSelected); }

bool EnvelopeSurfaceOverlayModel::changeSelectedTopology(bool (EnvelopeSurfaceAuthoring::*command)()) {
    if (!sourceCurrent() || (m_inputToken != 0 && !pressed())) {
        return false;
    }
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const bool accepted = (m_authoring.*command)();
    if (alive) {
        publish();
    }
    return accepted;
}

NumericCurveSource* EnvelopeSurfaceOverlayModel::curveSource() const {
    return m_numeric ? m_numeric->source() : nullptr;
}

bool EnvelopeSurfaceOverlayModel::pressed() const { return inputCaptureCurrent(m_inputToken, m_viewSource); }

int EnvelopeSurfaceOverlayModel::tool() const { return m_session.authoringTool(); }

bool EnvelopeSurfaceOverlayModel::selectTool(int tool) {
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const bool changed = m_session.selectAuthoringTool(tool);
    if (alive) {
        publish();
    }
    return changed;
}

void EnvelopeSurfaceOverlayModel::previewPointer(const PointInteractionContext& context, bool hovering) {
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    m_authoring.previewPointer(context, hovering);
    publishAxePreview(m_points, m_authoring.axePreview());
}

bool EnvelopeSurfaceOverlayModel::inputWheel(float deltaY, bool smooth, bool shift, bool command) {
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const auto radius = m_authoring.wheelAxe(deltaY, smooth, shift, command);
    if (!alive || !radius) {
        return radius.has_value();
    }
    const auto text = AxeToolInteraction::radiusFeedback(*radius);
    publishAxePreview(m_points, m_authoring.axePreview());
    if (alive) {
        Q_EMIT feedback(QString::fromUtf8(text.toRawUTF8()));
    }
    return true;
}

int EnvelopeSurfaceOverlayModel::inputCursor(bool) const {
    return static_cast<int>(m_authoring.selection().cursor());
}

void EnvelopeSurfaceOverlayModel::viewChanged(WaveformViewportModel* viewport) {
    const QPointer<WaveformViewportModel> view(viewport);
    const QPointer<NumericCurveSource> source = view ? view->source() : nullptr;
    if (source != m_viewSource) {
        const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
        finishOwnedInput(m_inputToken, false);
        if (!alive || (view && view->source() != source)) {
            return;
        }
        m_authoring.finishView();
        m_viewSource = source && source == curveSource() ? source : nullptr;
    }
    if (view && sourceCurrent()) {
        if (const auto context = pointInputContext(view, m_pointer, Qt::NoButton, Qt::NoModifier)) {
            directViewChanged(*context);
            return;
        }
    }
    publish();
}

void EnvelopeSurfaceOverlayModel::inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (!valid() || !sourceCurrent() || viewed != m_viewSource) {
        previewPointer(context, true);
        return;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    m_authoring.hover(context);
    if (alive) {
        publish();
    }
}

void EnvelopeSurfaceOverlayModel::leave() {
    m_authoring.leave();
    publish();
}

std::uint64_t EnvelopeSurfaceOverlayModel::inputPress(const PointInteractionContext& context,
        const NumericCurveSource* viewed) {
    if (!valid() || !sourceCurrent() || viewed != m_viewSource) {
        previewPointer(context);
        return 0;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const QPointer<NumericCurveSource> source(m_viewSource);
    std::uint64_t acceptedToken {};
    const auto token = m_authoring.press(context, [alive, &acceptedToken](std::uint64_t accepted) {
        acceptedToken = accepted;
        if (alive) {
            alive->m_inputToken = accepted;
        }
    });
    if (!alive) {
        return 0;
    }
    if (!source || source != m_viewSource || !inputCaptureCurrent(token, viewed)) {
        finishOwnedInput(acceptedToken);
        return 0;
    }
    publish();
    return alive && inputCaptureCurrent(token, viewed) ? token : 0;
}

bool EnvelopeSurfaceOverlayModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const {
    return token != 0 && token == m_inputToken && m_products && sourceCurrent() && viewed == m_viewSource
            && m_authoring.ownsInput(token);
}

bool EnvelopeSurfaceOverlayModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
        const NumericCurveSource* viewed) {
    if (!context) {
        return false;
    }
    if (!inputCaptureCurrent(token, viewed)) {
        previewPointer(*context);
        return false;
    }
    m_pointer = { context->pointer.localPosition.x, context->pointer.localPosition.y };
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const bool moved = m_authoring.move(*context, token);
    if (alive) {
        publish();
    }
    return moved;
}

void EnvelopeSurfaceOverlayModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
        const NumericCurveSource* viewed) {
    if (!inputCaptureCurrent(token, viewed)) {
        return;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    m_authoring.release(context, token);
    if (alive) {
        if (m_inputToken == token) {
            m_inputToken = 0;
        }
        publish();
    }
}

void EnvelopeSurfaceOverlayModel::finishOwnedInput(std::uint64_t token, bool notify) {
    if (token == 0 || token != m_inputToken) {
        return;
    }
    m_inputToken = 0;
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    m_authoring.finish(token);
    if (alive && notify) {
        publish();
    }
}

void EnvelopeSurfaceOverlayModel::inputFinish(std::uint64_t token) { finishOwnedInput(token); }

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> EnvelopeSurfaceOverlayModel::captureView(
        const PointInteractionContext& context) {
    if (!valid() || !sourceCurrent()) {
        return std::nullopt;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const QPointer<NumericCurveSource> source(m_viewSource);
    const auto captured = m_authoring.captureView(context);
    if (!alive || !source || source != m_viewSource || !captured || !viewTargetCurrent(captured->first)) {
        return std::nullopt;
    }
    publish();
    return alive && source && source == m_viewSource && viewTargetCurrent(captured->first) ? captured : std::nullopt;
}

bool EnvelopeSurfaceOverlayModel::viewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return m_products && sourceCurrent() && m_authoring.viewTargetCurrent(target);
}

bool EnvelopeSurfaceOverlayModel::updateView(const PointInteractionContext& context,
        const MeshLibrary::LayerTarget& target, const std::function<void(Vertex2)>& install) {
    if (!viewTargetCurrent(target)) {
        return false;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<EnvelopeSurfaceOverlayModel> alive(this);
    const bool accepted = m_authoring.viewPointer(context, target);
    // Install navigation before any changed publication can start a successor.
    if (accepted && install) {
        install(m_authoring.pointer());
    }
    if (alive) {
        publish();
    }
    return accepted;
}

void EnvelopeSurfaceOverlayModel::directViewChanged(const PointInteractionContext& context) {
    m_authoring.viewChanged(context);
    publish();
}

void EnvelopeSurfaceOverlayModel::notifyingViewChanged(const PointInteractionContext& context) {
    directViewChanged(context);
}

void EnvelopeSurfaceOverlayModel::inputViewReleased() {
    m_authoring.finishView();
    publish();
}

}
