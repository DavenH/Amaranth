#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <Inter/AxeToolInteraction.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Util/CycleEnums.h>

#include "SurfaceOverlayModel.h"
#include "GraphicProductsModel.h"
#include "Spectrum2DModel.h"
#include "Waveform2DModel.h"
#include "WaveformViewportModel.h"
#include "presentation/PointInputAdapter.h"

namespace CycleQt {

bool SurfaceOverlayModel::eraseSelected() { return changeSelectedTopology(&SurfaceAuthoring::eraseSelected); }
bool SurfaceOverlayModel::connectSelected() { return changeSelectedTopology(&SurfaceAuthoring::connectSelected); }
bool SurfaceOverlayModel::extrudeSelected() { return changeSelectedTopology(&SurfaceAuthoring::extrudeSelected); }

bool SurfaceOverlayModel::changeSelectedTopology(bool (SurfaceAuthoring::*command)(SurfaceAuthoring::Panel)) {
    if (!m_viewSource || (m_inputToken != 0 && !pressed())) {
        return false;
    }
    const QPointer<SurfaceOverlayModel> alive(this);
    const bool accepted = (m_session.surfaces().*command)(m_panel);
    if (alive) {
        publish();
    }
    return accepted;
}

SurfaceOverlayModel::SurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session,
        GraphicProductsModel& products, SurfaceAuthoring::Panel panel, QObject* parent) :
        SurfaceOverlaySource (parent)
    ,   m_session            (session)
    ,   m_settings           (engine.repository().get<Settings>("Settings"))
    ,   m_library            (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_panel              (panel)
    ,   m_products           (&products)
    ,   m_stage              (m_settings.getGlobalSettingValue(AppSettings::ViewStage)) {
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
    connect(&products, &GraphicProductsModel::preparationSettled, this, [this] { queueRefresh(); });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_notice.reset();
        m_products = nullptr;
        m_session.surfaces().retire(m_panel);
        publish();
    });
    m_subscription = session.subscribe(*this);
}

SurfaceOverlayModel::SurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, Waveform2DModel& raw,
        GraphicProductsModel& products, QObject* parent) :
        SurfaceOverlayModel(engine, session, products, SurfaceAuthoring::Panel::Waveform, parent) {
    setObjectName(QStringLiteral("waveformSurfaceOverlayModel"));
    bindProducer(raw);
    m_prepare = [this, source = QPointer<Waveform2DModel>(&raw)] {
        if (source) {
            m_session.surfaces().prepareTime(source->status());
        }
    };
    queueRefresh(true);
}

SurfaceOverlayModel::SurfaceOverlayModel(CycleEngineBootstrap& engine, PresetSession& session, Spectrum2DModel& raw,
        GraphicProductsModel& products, QObject* parent) :
        SurfaceOverlayModel(engine, session, products, SurfaceAuthoring::Panel::Spectrum, parent) {
    setObjectName(QStringLiteral("spectrumSurfaceOverlayModel"));
    bindProducer(raw);
    m_prepare = [this, source = QPointer<Spectrum2DModel>(&raw)] {
        if (source) {
            m_session.surfaces().prepareSpectrum(source->preparedPublication());
        }
    };
    queueRefresh(true);
}

template<class Producer>
void SurfaceOverlayModel::bindProducer(Producer& raw) {
    m_raw = &raw;
    const QPointer<Producer> source(&raw);
    m_rawSettled = [source] { return source && source->isSettled(); };
    m_rawPrepared = [source](const Round& round) { return source && source->preparedFor(round); };
    m_rawRevision = [source] { return source ? source->preparationRevision() : 0; };
    connect(&raw, &Producer::changed, this, [this] { queueRefresh(); });
    connect(&raw, &Producer::preparationSettled, this, [this] { queueRefresh(); });
    connect(&raw, &Producer::preparationInvalidated, this, &SurfaceOverlayModel::sourceInvalidated);
    connect(&raw, &QObject::destroyed, this, [this] {
        m_notice.reset();
        m_raw = nullptr;
        m_session.surfaces().retire(m_panel);
        publish();
    });
}

SurfaceOverlayModel::~SurfaceOverlayModel() {
    m_completionSubscription.reset();
    m_subscription.reset();
    finishOwnedInput(m_inputToken, false);
}

bool SurfaceOverlayModel::settled() const {
    return m_raw && m_products && m_rawSettled && m_rawSettled() && m_products->isSettled();
}

void SurfaceOverlayModel::sourceInvalidated() {
    m_invalidated = true;
    m_session.surfaces().awaitPrepared(m_panel);
    publish();
}

void SurfaceOverlayModel::queueRefresh(bool prepare) {
    m_pending |= prepare;
    if (m_queued || !m_raw || !m_products) {
        return;
    }
    m_queued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_queued = false;
        const QPointer<SurfaceOverlayModel> alive(this);
        m_session.surfaces().flushPending(m_panel);
        if (alive) {
            refresh();
        }
    }, Qt::QueuedConnection);
}

void SurfaceOverlayModel::refresh(const Round& round) {
    if (round ? !m_products || !m_products->isCurrentRound(round) || !m_rawPrepared || !m_rawPrepared(round)
              : !settled()) {
        return;
    }
    const auto rawRevision = m_rawRevision();
    const auto scratchRevision = m_products->scratchPreparationRevision();
    const bool scratchChanged = m_session.surfaces().hasScratchDependency(m_panel)
            && scratchRevision != m_scratchRevision;
    const bool prepare = std::exchange(m_pending, false) || rawRevision != m_preparedRevision || scratchChanged;
    m_preparedRevision = rawRevision;
    m_scratchRevision = scratchRevision;
    const bool resume = std::exchange(m_invalidated, false);
    QPointer<SurfaceOverlayModel> alive(this);
    if (prepare) {
        const auto run = m_prepare;
        run();
    } else if (resume) {
        m_session.surfaces().resumePrepared(m_panel);
    }
    if (alive && (!round || (m_products && m_products->isCurrentRound(round)))) {
        publish();
    }
}

void SurfaceOverlayModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round) || !m_rawPrepared || !m_rawPrepared(round)) {
        return;
    }
    m_notice = round;
    refresh(round);
}

void SurfaceOverlayModel::publishCompleted(const Round& round) {
    if (m_notice != round || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_notice.reset();
    publish();
}

void SurfaceOverlayModel::sessionChanged(unsigned changes) {
    bool prepare = (changes & PresetSession::DocumentChanged) != 0;
    const int stage = m_settings.getGlobalSettingValue(AppSettings::ViewStage);
    const bool stageChanged = std::exchange(m_stage, stage) != stage;
    if (stageChanged) {
        const QPointer<SurfaceOverlayModel> alive(this);
        finishOwnedInput(m_inputToken, false);
        if (!alive) {
            return;
        }
    }
    prepare |= stageChanged;
    if ((changes & (PresetSession::EnvelopeGraphicChanged | PresetSession::EnvelopeActivationChanged)) != 0) {
        prepare |= m_session.surfaces().envelopeAffectsPaths(m_panel,
                m_settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup));
    }
    if ((changes & PresetSession::EnvelopeGraphicGlobalChanged) != 0) {
        prepare |= m_session.surfaces().hasScratchDependency(m_panel);
    }
    queueRefresh(prepare);
    publish();
}

void SurfaceOverlayModel::vertexDisplayChanged() {
    publish();
}

void SurfaceOverlayModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.generation != m_library.getLoadGeneration()
            || change.target.group != LayerGroups::GroupGuideCurve) {
        return;
    }
    const bool global = change.graphics == PresetSession::SourceLayerRefresh::Graphics::Global;
    if (!global && !m_library.isLayerTarget(change.target)) {
        return;
    }
    const bool affected = m_session.surfaces().guideAffectsPaths(m_panel, global ? -1 : change.target.layer)
            || (global && m_session.surfaces().hasScratchDependency(m_panel));
    if (change.bindingPrepared || change.graphics != PresetSession::SourceLayerRefresh::Graphics::None) {
        queueRefresh(affected);
    }
}

void SurfaceOverlayModel::surfaceAuthoringChanged(unsigned repaints) {
    const unsigned expected = m_panel == SurfaceAuthoring::Panel::Waveform
            ? SurfaceAuthoring::WaveformSurface : SurfaceAuthoring::SpectrumSurface;
    if ((repaints & expected) != 0) {
        publish();
    }
}

void SurfaceOverlayModel::retainPendingPaint(MeshSurfaceOverlay::Product& data, int& oppositeCube,
                                            bool membershipPending) const {
    if (!membershipPending || !m_invalidated || !m_points || !m_surface) {
        return;
    }
    data.geometry = m_points->geometry;
    data.selection = m_points->selection;
    data.geometryRevision = m_points->geometryRevision;
    data.selectionRevision = m_points->selectionRevision;
    if (data.paths != m_surface->paths) {
        oppositeCube = m_surface->oppositeCube;
    }
    data.paths = m_surface->paths;
    data.pairCubes = m_surface->pairCubes;
}

void SurfaceOverlayModel::publish() {
    if (!inputCaptureCurrent(m_inputToken, m_viewSource)) {
        const QPointer<SurfaceOverlayModel> alive(this);
        finishOwnedInput(m_inputToken, false);
        if (!alive) {
            return;
        }
    }
    auto product = m_session.surfaces().product(m_panel);
    auto& data = product.overlay;
    retainPendingPaint(data, product.oppositeCube, product.membershipPending);
    const bool available = m_raw && m_products;
    const bool valid = available && data.valid && !m_invalidated && settled();
    SurfaceOverlayProduct surface { data.paths, data.pairCubes, product.oppositeCube,
                                   data.pointSizeScale, available && data.visible, available && data.tagsVisible };
    const auto axe = m_session.surfaces().axePreview(m_panel);
    const bool overlayChanged = !m_points || !m_points->selectionOverlay
            || !(*m_points->selectionOverlay == product.selection);
    const bool pointsChanged = !m_points || m_points->geometry != data.geometry || m_points->selection != data.selection
            || m_points->visible != surface.visible || m_points->pointSizeScale != data.pointSizeScale || overlayChanged || m_points->axePreview != axe;
    const bool surfaceChanged = !m_surface || !(*m_surface == surface);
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
                ? std::make_shared<const SelectionOverlayPresentation::State>(product.selection)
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
    m_changedPending |= pointsChanged || surfaceChanged || validChanged || inputChanged || cursorChanged;
    notify();
}

void SurfaceOverlayModel::notify() {
    if (m_notice && (!m_products || !m_products->isCurrentRound(m_notice))) {
        m_notice.reset();
    }
    if (!m_notice && std::exchange(m_changedPending, false)) {
        Q_EMIT changed();
    }
}

void SurfaceOverlayModel::viewChanged(WaveformViewportModel* viewport) {
    const QPointer<NumericCurveSource> source = viewport ? viewport->source() : nullptr;
    if (source != m_viewSource) {
        finishOwnedInput(m_inputToken, false);
        m_viewSource = source;
    }
    if (const auto context = pointInputContext(viewport, m_pointer, Qt::NoButton, Qt::NoModifier)) {
        directViewChanged(*context);
    } else {
        publish();
    }
}

void SurfaceOverlayModel::hoverAt(WaveformViewportModel* viewport, qreal x, qreal y, int modifiers) {
    if (const auto context = pointInputContext(viewport, { x, y }, Qt::NoButton, Qt::KeyboardModifiers(modifiers))) {
        inputHover(*context, viewport->source());
    }
}

NumericCurveSource* SurfaceOverlayModel::curveSource() const { return m_viewSource; }

bool SurfaceOverlayModel::pressed() const {
    return inputCaptureCurrent(m_inputToken, m_viewSource);
}

int SurfaceOverlayModel::tool() const { return m_session.authoringTool(); }

bool SurfaceOverlayModel::selectTool(int tool) {
    const QPointer<SurfaceOverlayModel> alive(this);
    const bool changed = m_session.selectAuthoringTool(tool);
    if (alive) {
        publish();
    }
    return changed;
}

void SurfaceOverlayModel::previewPointer(const PointInteractionContext& context, bool hovering) {
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    m_session.surfaces().previewPointer(m_panel, context, hovering);
    publishAxePreview(m_points, m_session.surfaces().axePreview(m_panel));
}

bool SurfaceOverlayModel::inputWheel(float deltaY, bool smooth, bool shift, bool command) {
    const QPointer<SurfaceOverlayModel> alive(this);
    const auto radius = m_session.surfaces().wheelAxe(m_panel, deltaY, smooth, shift, command);
    if (!alive || !radius) {
        return radius.has_value();
    }
    const auto text = AxeToolInteraction::radiusFeedback(*radius);
    publishAxePreview(m_points, m_session.surfaces().axePreview(m_panel));
    if (alive) {
        Q_EMIT feedback(QString::fromUtf8(text.toRawUTF8()));
    }
    return true;
}

int SurfaceOverlayModel::inputCursor(bool) const {
    return static_cast<int>(m_session.surfaces().selection(m_panel).cursor());
}

void SurfaceOverlayModel::inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (!settled() || !m_viewSource || viewed != m_viewSource) {
        previewPointer(context, true);
        return;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<SurfaceOverlayModel> alive(this);
    m_session.surfaces().hoverSurface(m_panel, context);
    if (alive) {
        publish();
    }
}

void SurfaceOverlayModel::leave() {
    const QPointer<SurfaceOverlayModel> alive(this);
    m_session.surfaces().leaveSurface(m_panel);
    if (alive) {
        publish();
    }
}

std::uint64_t SurfaceOverlayModel::inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) {
    if (!settled() || !m_viewSource || viewed != m_viewSource) {
        previewPointer(context);
        return 0;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<SurfaceOverlayModel> alive(this);
    const QPointer<NumericCurveSource> source(m_viewSource);
    std::uint64_t acceptedToken {};
    const auto token = m_session.surfaces().press(m_panel, context, [alive, &acceptedToken](std::uint64_t accepted) {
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

bool SurfaceOverlayModel::inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const {
    return token != 0 && token == m_inputToken && m_viewSource && viewed == m_viewSource
            && m_session.surfaces().ownsInput(m_panel, token);
}

bool SurfaceOverlayModel::inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                                    const NumericCurveSource* viewed) {
    if (!context) {
        return false;
    }
    if (!inputCaptureCurrent(token, viewed)) {
        previewPointer(*context);
        return false;
    }
    m_pointer = { context->pointer.localPosition.x, context->pointer.localPosition.y };
    const QPointer<SurfaceOverlayModel> alive(this);
    const bool moved = m_session.surfaces().move(m_panel, *context, token);
    if (alive) {
        publish();
    }
    return moved;
}

void SurfaceOverlayModel::inputRelease(const PointInteractionContext& context, std::uint64_t token,
                                       const NumericCurveSource* viewed) {
    if (!inputCaptureCurrent(token, viewed)) {
        return;
    }
    m_pointer = { context.pointer.localPosition.x, context.pointer.localPosition.y };
    const QPointer<SurfaceOverlayModel> alive(this);
    m_session.surfaces().release(m_panel, context, token);
    if (alive) {
        if (m_inputToken == token) {
            m_inputToken = 0;
        }
        publish();
    }
}

void SurfaceOverlayModel::finishOwnedInput(std::uint64_t token, bool notify) {
    if (token == 0 || token != m_inputToken) {
        return;
    }
    m_inputToken = 0;
    m_session.surfaces().finish(m_panel, token);
    if (notify) {
        publish();
    }
}

void SurfaceOverlayModel::inputFinish(std::uint64_t token) { finishOwnedInput(token); }

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> SurfaceOverlayModel::captureView(const PointInteractionContext&) {
    return std::nullopt;
}

bool SurfaceOverlayModel::viewTargetCurrent(const MeshLibrary::LayerTarget&) const { return false; }

bool SurfaceOverlayModel::updateView(const PointInteractionContext&, const MeshLibrary::LayerTarget&,
                                    const std::function<void(Vertex2)>&) { return false; }

void SurfaceOverlayModel::directViewChanged(const PointInteractionContext& context) {
    m_session.surfaces().setSurfaceView(m_panel,
            { context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    m_session.surfaces().viewChanged(m_panel, context);
    publish();
}

void SurfaceOverlayModel::notifyingViewChanged(const PointInteractionContext& context) { directViewChanged(context); }

void SurfaceOverlayModel::inputViewReleased() {}

}
