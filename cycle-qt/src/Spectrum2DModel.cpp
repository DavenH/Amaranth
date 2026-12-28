#include <utility>

#include <QMetaObject>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Inter/SpectrumPointerInteraction.h>
#include <UI/Presentation/SpectrogramPresentation.h>

#include <Util/CycleEnums.h>
#include <Util/LogRegions.h>

#include "Spectrum2DModel.h"
#include "GraphicProductsModel.h"
#include "WaveformViewportModel.h"
#include "domain/NumericWaveformSnapshot.h"

namespace CycleQt {
namespace {
    CurveViewportPresentation presentation(CycleEngineBootstrap& engine) {
        const auto margin = engine.repository().get<AppConstants>("AppConstants")
                .getRealAppConstant(Constants::SpectralMargin);
        return Spectrum2DPresentation::viewport(static_cast<float>(margin));
    }

    bool curvePositionChanged(const CycleMorphDocument::Snapshot& before,
                              const CycleMorphDocument::Snapshot& after) {
        return before.primaryAxis != after.primaryAxis || before.values[0] != after.values[0]
                || before.values[1] != after.values[1] || before.values[2] != after.values[2];
    }

    CurveStyle curveStyle(const SpectrumGraphicSource::Publication& publication) {
        const auto colours = SpectrogramPresentation::curveColours(publication.bipolar);
        return { publication.bipolar, colours.positive, colours.negative };
    }
}

Spectrum2DModel::Spectrum2DModel(CycleEngineBootstrap& engine, PresetSession& session,
                               GraphicProductsModel& products, QObject* parent) :
        Spectrum2DSource           (parent)
    ,   m_logFrequencyTensionScale (engine.repository().get<AppConstants>("AppConstants")
            .getRealAppConstant(Constants::LogFreqTensionScale))
    ,   m_observedMorph            (products.morph())
    ,   m_intents                  (engine.morphDocument().snapshot())
    ,   m_graphics                 (engine.repository())
    ,   m_tagCapture               (engine.repository())
    ,   m_source                   (presentation(engine), this)
    ,   m_products                 (&products)
    ,   m_library                  (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_morph                    (engine.morphDocument())
    ,   m_settings                 (engine.repository().get<Settings>("Settings"))
    ,   m_logRegions               (engine.repository().get<LogRegions>("LogRegions")) {
    setObjectName(QStringLiteral("spectrum2DModel"));
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const auto& round) { prepareCompleted(round); },
            [this](const auto& round) { publishCompleted(round); });
    connect(&products, &GraphicProductsModel::preparationSettled, this, &Spectrum2DModel::settleInput);
    connect(&products, &QObject::destroyed, this, &Spectrum2DModel::providerRetired);

    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    updatePointSize();
    queueRefresh(Curve | Bars);
}

Spectrum2DModel::~Spectrum2DModel() {
    m_completionSubscription.reset();
}

bool Spectrum2DModel::isSettled() const {
    return m_products && m_products->isSettled() && !numericRefreshPending() && m_refreshDepth == 0
            && m_preparationRequests != 0 && m_publishedLoadGeneration == m_library.getLoadGeneration()
            && !curveNeedsPreparation(0, m_morph.snapshot());
}

void Spectrum2DModel::updatePointer(WaveformViewportModel* viewport, qreal x, qreal y, bool inside) {
    const auto sequence = ++m_pointerSequence;
    auto state = m_hover;
    state.mouseOver = inside;
    if (!inside) {
        publishHover(state);
        return;
    }
    if (!pointerReady()) {
        return;
    }
    const auto view = viewport ? viewport->snapshot() : nullptr;
    if (!view || view->bounds.width <= 0 || view->bounds.height <= 0
            || !ViewportGeometry::isValidZoom(view->zoom)) {
        return;
    }
    const float worldX = m_prepared->frequencyLimits.clipValue(
            ViewportGeometry::invertX(juce::roundToInt(x), view->bounds, view->zoom));
    const float worldY = ViewportGeometry::invertY(juce::roundToInt(y), view->bounds, view->zoom);
    state.closestHarmonic = SpectrumPointerInteraction::closestHarmonic(
            worldX, m_hoverHarmonicCount, m_logFrequencyTensionScale);
    ++m_hoverQueries;
    const auto message = pointerReadout(worldX, worldY, state.closestHarmonic);
    const auto generation = m_library.getLoadGeneration();
    const auto epoch = m_hoverEpoch;
    const QPointer<Spectrum2DModel> alive(this);
    publishHover(state);
    if (alive && sequence == m_pointerSequence && epoch == m_hoverEpoch
            && generation == m_library.getLoadGeneration() && pointerReady()) {
        ++m_readouts;
        Q_EMIT feedback(message);
    }
}

QString Spectrum2DModel::pointerReadout(float worldX, float worldY, int harmonic) const {
    const auto& prepared = *m_prepared;
    const auto message = SpectrumPointerInteraction::coordinates({
            { prepared.column.data(), int(prepared.column.size()) }, m_firstColumnSize,
            prepared.selectedMidiKey, harmonic, prepared.magnitude, prepared.phaseScale,
            prepared.amplitudeTension });
    const auto text = message ? *message : CurvePresentation::pointerCoordinates(worldX, worldY);
    return QString::fromUtf8(text.toRawUTF8());
}

bool Spectrum2DModel::pointerReady() const {
    return m_prepared && m_products && m_products->isSettled() && !numericRefreshPending()
            && m_publishedLoadGeneration == m_library.getLoadGeneration()
            && (m_publication.status == SpectrumGraphicSource::Status::Ready
                || m_publication.status == SpectrumGraphicSource::Status::Empty);
}

void Spectrum2DModel::publishHover(Spectrum2DPresentation::State state) {
    if (!(state == m_hover)) {
        m_hover = state;
        Q_EMIT hoverChanged();
    }
}

bool Spectrum2DModel::updatePointSize() {
    const int scale = m_settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    return std::exchange(m_hover.pointSizeScale, scale) != scale;
}

void Spectrum2DModel::vertexDisplayChanged() {
    m_publication.drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    const bool sizeChanged = updatePointSize();
    auto tags = m_source.curveGuideTags();
    tags.rawPointSize = m_hover.pointSizeScale;
    const QPointer<Spectrum2DModel> alive(this);
    m_source.publishState({ m_source.state().active, m_publication.drawScales }, std::move(tags));
    if (alive && sizeChanged) {
        Q_EMIT hoverChanged();
    }
}

void Spectrum2DModel::processingStageChanged() {
    const auto target = m_library.currentLayerTarget(m_graphics.currentGroup());
    m_intents.processingStageChanged({ target, m_library.getEffectiveMesh(target.group),
            m_products ? m_products->authoredInputPreparationRevision() : 0 });
    queueRefresh(Curve | Bars);
}

void Spectrum2DModel::sessionChanged(unsigned changes) {
    const QPointer<Spectrum2DModel> alive(this);
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_intents.restored(m_morph.snapshot());
        queueRefresh(Curve | Bars);
        return;
    }
    if ((changes & PresetSession::MorphChanged) != 0) {
        ++m_hoverEpoch;
        m_intents.morphChanged(m_morph.snapshot());
    }
    if ((changes & PresetSession::EnvelopeGraphicChanged) != 0
            && m_graphics.envelopeAffectsCrossSection(m_settings.getGlobalSetting(AppSettings::CurrentEnvGroup))) {
        m_intents.sourceChanged();
        queueRefresh(Curve | Bars);
        if (!alive) {
            return;
        }
    }
    if ((changes & PresetSession::SpectrumDomainChanged) != 0) {
        ++m_hoverEpoch;
        m_intents.sourceChanged();
    }
    const int group = m_graphics.currentGroup();
    if (((changes & PresetSession::MagnitudeLayerActiveChanged) != 0 && group == LayerGroups::GroupSpect)
            || ((changes & PresetSession::PhaseLayerActiveChanged) != 0 && group == LayerGroups::GroupPhase)) {
        queueRefresh(Activity | Bars);
        if (!alive) {
            return;
        }
    }
    if ((changes & PresetSession::SpectralLayerModeChanged) != 0 && group == LayerGroups::GroupSpect) {
        queueRefresh(Material | Bars);
        if (!alive) {
            return;
        }
    }
    // Morph pulls follow the canonical provider's position/column publication, not
    // an independent grid-preparation decision. Pan alone is not a raw-curve input.
    if ((changes & PresetSession::StateChanged) != 0 && (changes & PresetSession::MorphChanged) == 0) {
        queueRefresh(Bars);
    }
}

void Spectrum2DModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    const auto& target = change.target;
    if (target.group != m_graphics.currentGroup() || !m_library.isCurrentLayerTarget(target)) {
        return;
    }
    if (change.selectedBindingChanged) {
        m_intents.layerSelected();
        queueRefresh(Curve | Bars);
    } else if (change.bindingPrepared) {
        m_preparedRead = PreparedRead { target, m_library.getEffectiveMesh(target.group) };
        queueRefresh(Prepared | Bars);
    } else if (change.graphics != PresetSession::SourceLayerRefresh::Graphics::None) {
        queueRefresh(Tags);
    }
}

bool Spectrum2DModel::selectedSourceChanged() const {
    const int group = m_graphics.currentGroup();
    return group != m_publication.group || m_library.getCurrentIndex(group) != m_publication.layer
            || m_library.getCurrentLayer(group).mutationStamp != m_selectedSlotStamp;
}

void Spectrum2DModel::layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) {
    if (cause == MeshLibrary::ChangeCause::ScratchRoute) {
        if (sourceGroup == m_graphics.currentGroup()) {
            m_intents.sourceChanged();
            queueRefresh(Curve | Bars);
        }
        return;
    }
    if (group == m_graphics.currentGroup()) {
        if (cause == MeshLibrary::ChangeCause::Selection || cause == MeshLibrary::ChangeCause::Reorder) {
            m_intents.layerSelected();
        } else if (index < 0 || index == m_library.getCurrentIndex(group) || selectedSourceChanged()) {
            m_intents.sourceChanged();
        }
        if (index < 0 || index == m_library.getCurrentIndex(group) || selectedSourceChanged()) {
            queueRefresh(Curve | Bars);
        }
    } else {
        dependencyChanged(group);
    }
}

void Spectrum2DModel::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause cause) {
    if (group == m_graphics.currentGroup()) {
        // An owner notification can describe in-place content with unchanged slot/pointer identity.
        if (cause == MeshLibrary::ChangeCause::Preview || cause == MeshLibrary::ChangeCause::Replacement
                || cause == MeshLibrary::ChangeCause::LocalContent) {
            m_intents.effectiveBindingChanged();
        } else if (cause != MeshLibrary::ChangeCause::Selection) {
            m_intents.sourceChanged();
        }
        queueRefresh(Curve | Bars);
    } else {
        dependencyChanged(group);
    }
}

void Spectrum2DModel::layerAdded(int group, int, MeshLibrary::ChangeCause cause) {
    membershipChanged(group, cause);
}

void Spectrum2DModel::layerRemoved(int group, int, MeshLibrary::ChangeCause cause) {
    if (group == LayerGroups::GroupGuideCurve) {
        queueRefresh(Tags);
    }
    membershipChanged(group, cause);
}

void Spectrum2DModel::membershipChanged(int group, MeshLibrary::ChangeCause cause) {
    if (group == m_graphics.currentGroup()) {
        if (cause == MeshLibrary::ChangeCause::Selection) {
            m_intents.layerSelected();
        } else if (selectedSourceChanged()) {
            m_intents.sourceChanged();
        }
        if (cause == MeshLibrary::ChangeCause::Selection || selectedSourceChanged()) {
            queueRefresh(Curve | Bars);
        }
    } else {
        dependencyChanged(group);
    }
}

void Spectrum2DModel::dependencyChanged(int group) {
    if (m_graphics.envelopeAffectsCrossSection(group)
            || (group == LayerGroups::GroupGuideCurve && m_graphics.guideAffectsCrossSection())) {
        m_intents.sourceChanged();
        queueRefresh(Curve | Bars);
    }
}

void Spectrum2DModel::queueRefresh(unsigned requests) {
    if ((requests & ~Tags) != 0) {
        ++m_hoverEpoch;
        m_settlementPending = true;
    }
    m_pending |= requests;
    const QPointer<Spectrum2DModel> alive(this);
    if (m_refreshDepth == 0 && requests != Tags
            && ((requests & Prepared) != 0 || curveNeedsPreparation(requests, m_morph.snapshot()))) {
        Q_EMIT preparationInvalidated();
    }
    if (!alive) {
        return;
    }
    if (m_pending != 0 && !canRefreshLocal()) {
        if (m_products) {
            m_products->requestAuthoredRefresh();
        }
        return;
    }
    if (m_refreshQueued || m_pending == 0) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refreshLocal();
    }, Qt::QueuedConnection);
}

bool Spectrum2DModel::canRefreshLocal() const {
    return m_products && m_products->isSettled() && m_products->completedPublication()
            && (m_pending & (Curve | Prepared)) == 0 && !curveNeedsPreparation(m_pending, m_morph.snapshot());
}

void Spectrum2DModel::refreshLocal() {
    if (m_pending == 0) {
        return;
    }
    if (!canRefreshLocal()) {
        if (m_products) {
            m_products->requestAuthoredRefresh();
        }
        return;
    }
    const auto round = m_products->completedPublication();
    const auto requests = std::exchange(m_pending, 0u);
    const auto intent = m_intents.take();
    const QPointer<Spectrum2DModel> alive(this);
    ++m_refreshDepth;
    refresh(requests, intent, round);
    if (!alive) {
        return;
    }
    publishCompleted(round);
    if (alive) {
        --m_refreshDepth;
        settleInput();
    }
}

void Spectrum2DModel::prepareCompleted(const GraphicCompletion::Round& round) {
    m_notice.reset();
    auto requests = std::exchange(m_pending, 0u);
    if (round->columnsChanged || round->positionChanged) {
        requests |= Bars;
    }
    if (round->playbackPosition) {
        m_intents.playbackPositionPublished();
        requests |= Curve | Bars;
    }
    if (round->morphRefresh) {
        m_intents.sourceChanged();
        requests |= Curve | Bars;
    }
    m_settlementPending |= (requests & ~Tags) != 0;
    const auto intent = m_intents.take();
    ++m_refreshDepth;
    const QPointer<Spectrum2DModel> alive(this);
    refresh(requests, intent, round);
    if (alive) {
        --m_refreshDepth;
    }
}

void Spectrum2DModel::publishCompleted(const GraphicCompletion::Round& round) {
    if (!m_notice || m_notice->round != round || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    const auto notice = std::exchange(m_notice, std::nullopt);
    notifyCompleted(notice->source, round);
}

void Spectrum2DModel::providerRetired() {
    m_completionSubscription.reset();
    m_notice.reset();
    m_products.clear();
    notifyCompleted(m_source.installState(m_source.state()));
}

void Spectrum2DModel::notifyCompleted(const NumericCurveSource::Changes& source,
                                      const GraphicCompletion::Round& round) {
    const QPointer<Spectrum2DModel> alive(this);
    const auto current = [&] {
        return alive && (!round || (m_products && m_products->isCurrentRound(round)));
    };
    m_source.notify(source);
    if (current() && std::exchange(m_spectrumNotificationPending, false)) {
        Q_EMIT spectrumChanged();
    }
    if (current() && std::exchange(m_pointSizeNotificationPending, false)) {
        Q_EMIT hoverChanged();
    }
    if (current() && std::exchange(m_changedNotificationPending, false)) {
        Q_EMIT changed();
    }
}

void Spectrum2DModel::settleInput() {
    if (m_settlementPending && isSettled()) {
        m_settlementPending = false;
        Q_EMIT preparationSettled();
    }
}

bool Spectrum2DModel::curveNeedsPreparation(unsigned requests, const CycleMorphDocument::Snapshot& morph,
                                           bool seeded) const {
    const bool drawWave = m_settings.getGlobalSetting(AppSettings::DrawWave) != 0;
    return seeded || (requests & Curve) != 0 || selectedSourceChanged()
            || curvePositionChanged(m_observedMorph, morph)
            || drawWave != (m_publication.status == SpectrumGraphicSource::Status::UnsupportedDrawWave);
}

bool Spectrum2DModel::refreshCurve(unsigned requests, Intent intent, const GraphicCompletion::Round& round,
                                  std::optional<CurveLayer>& curve) {
    const auto& morph = round->morph;
    const bool prepare = curveNeedsPreparation(requests, morph, intent.seed != AuthoredSourceIntent::Seed::None);
    const auto read = std::exchange(m_preparedRead, std::nullopt);
    std::optional<SpectrumGraphicSource::Publication> prepared;
    if (!prepare && read) {
        if (!m_graphics.isPreparedBinding(read->target, read->expected)) {
            m_intents.sourceChanged();
            queueRefresh(Curve | Bars);
            return false;
        }
        prepared = m_graphics.preparedCurrent();
    }
    if (!prepare && !prepared) {
        return true;
    }
    const QPointer<Spectrum2DModel> alive(this);
    const auto generation = m_library.getLoadGeneration();
    const auto epoch = m_hoverEpoch;
    curve = prepareCurve(intent, static_cast<float>(morph.value(morph.primaryAxis)), *round, prepared ? &*prepared : nullptr);
    if (!alive) {
        return false;
    }
    if (generation != m_library.getLoadGeneration() || epoch != m_hoverEpoch) {
        queueRefresh(Curve | Bars);
        return false;
    }
    return true;
}

void Spectrum2DModel::refresh(unsigned requests, Intent intent, const GraphicCompletion::Round& round) {
    if (m_products == nullptr) {
        return;
    }
    const auto& morph = round->morph;
    std::optional<CurveLayer> curve;
    if (!refreshCurve(requests, intent, round, curve)) {
        return;
    }
    m_observedMorph = morph;
    const bool retainedStage = intent.projection == AuthoredSourceIntent::Projection::EstablishedState
            && m_publication.status != SpectrumGraphicSource::Status::Ready
            && m_publication.status != SpectrumGraphicSource::Status::Empty;
    const bool spectrumChanged = !retainedStage && prepareSpectrum(*round);
    m_publication.drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    const bool stateChanged = refreshCurveMetadata(curve ? 0u : requests)
            || m_source.state().drawScales != m_publication.drawScales;
    const bool sizeChanged = updatePointSize();
    auto tags = m_source.curveGuideTags();
    tags.rawPointSize = m_hover.pointSizeScale;
    if (!retainedStage && (curve || (requests & Tags) != 0)) {
        tags = captureTags();
    }
    m_publishedLoadGeneration = round->loadGeneration;
    CompletionNotice notice { round };
    if (curve) {
        notice.source = m_source.installLayers({ std::move(*curve) },
                { m_publication.active, m_publication.drawScales }, {}, std::move(tags));
    } else if (stateChanged) {
        auto layers = m_source.layers();
        layers.front().style = curveStyle(m_publication);
        notice.source = m_source.installLayers(std::move(layers), { m_publication.active, m_publication.drawScales },
                m_source.metadata(), std::move(tags));
    } else if ((requests & Tags) != 0) {
        notice.source = m_source.installState(m_source.state(), std::move(tags));
    } else {
        notice.source = m_source.installState(m_source.state());
    }
    m_spectrumNotificationPending |= spectrumChanged;
    m_pointSizeNotificationPending |= sizeChanged;
    m_changedNotificationPending |= curve.has_value() || spectrumChanged || stateChanged;
    m_notice = std::move(notice);
}

bool Spectrum2DModel::numericRefreshPending() const {
    return (m_pending & ~Tags) != 0;
}

CurveGuideTagPublication Spectrum2DModel::captureTags() {
    CurveGuideTagPublication tags { nullptr, m_settings.getGlobalSettingValue(AppSettings::PointSizeScale) };
    using Status = SpectrumGraphicSource::Status;
    if (m_publication.status != Status::Ready && m_publication.status != Status::Empty) {
        m_tagCapture.clear();
        return tags;
    }
    const auto target = m_publication.target;
    tags.prepared = m_tagCapture.capture(m_publication.snapshot, target,
            [this, &target](const Mesh* mesh) { return m_graphics.isPreparedBinding(target, mesh); }, true);
    return tags;
}

bool Spectrum2DModel::refreshCurveMetadata(unsigned requests) {
    const bool activity = (requests & Activity) != 0;
    const bool material = (requests & Material) != 0;
    if (activity) {
        m_publication.active = m_graphics.isCurrentActive();
    }
    if (material) {
        const auto* props = m_library.getCurrentProps(m_publication.group);
        m_publication.mode = props != nullptr ? props->mode : m_publication.mode;
        m_publication.bipolar = SpectrumGraphicSource::curveIsBipolar(m_publication.magnitude, m_publication.mode);
    }
    return activity || material;
}

CurveLayer Spectrum2DModel::prepareCurve(Intent intent, float progress, const CompletedGraphicRound& round,
                                         const SpectrumGraphicSource::Publication* prepared) {
    const auto previousStatus = m_publication.status;
    bool retainCurve {};
    if (prepared != nullptr) {
        ++m_preparedReads;
        m_publication = *prepared;
    } else if (intent.projection == AuthoredSourceIntent::Projection::EstablishedState) {
        auto publication = m_graphics.preparedCurrent();
        if (m_settings.getGlobalSetting(AppSettings::DrawWave) != 0) {
            publication.status = SpectrumGraphicSource::Status::UnsupportedDrawWave;
        } else if (intent.established && m_products
                && intent.established->completed(round.authoredInputRevision)) {
            auto prepared = m_graphics.prepareEstablishedState(intent.established->target, intent.established->expected);
            if (prepared.status == SpectrumGraphicSource::Status::Ready || prepared.status == SpectrumGraphicSource::Status::Empty) {
                publication = std::move(prepared);
            } else {
                publication.status = prepared.status;
            }
        } else {
            publication.status = m_products
                    && round.status == GraphicProductsSource::Status::GuidesUnavailable
                    ? SpectrumGraphicSource::Status::GuidesUnavailable : SpectrumGraphicSource::Status::SourceUnavailable;
        }
        retainCurve = publication.status != SpectrumGraphicSource::Status::Ready
                && publication.status != SpectrumGraphicSource::Status::Empty;
        if (retainCurve) {
            publication.snapshot = m_publication.snapshot;
        }
        m_publication = std::move(publication);
    } else if (intent.projection == AuthoredSourceIntent::Projection::EffectiveBinding) {
        m_publication = m_graphics.prepareEffectiveBinding();
    } else if (intent.projection == AuthoredSourceIntent::Projection::LayerSelection) {
        m_publication = m_graphics.prepareLayerSelection();
    } else if (intent.projection == AuthoredSourceIntent::Projection::PrimaryPosition) {
        m_publication = m_graphics.preparePrimaryPositionWithEstablishedSeeds(progress);
    } else {
        m_publication = m_graphics.prepareCrossSection();
    }
    if (prepared == nullptr) {
        ++m_preparationRequests;
    }
    if (m_publication.status == SpectrumGraphicSource::Status::Ready || m_publication.status == SpectrumGraphicSource::Status::Empty) {
        ++m_preparationRevision;
    }
    m_selectedSlotStamp = m_library.getCurrentLayer(m_publication.group).mutationStamp;
    m_title = QString::fromUtf8(m_publication.magnitude
            ? Spectrum2DPresentation::magnitudeTitle : Spectrum2DPresentation::phaseTitle);
    CurveLayer curve;
    if (retainCurve) {
        if (!m_source.layers().empty()) {
            curve = m_source.layers().front();
        }
    } else {
        curve.samples = numericWaveformSnapshot(m_publication.snapshot, m_publication.active, m_publication.drawScales);
        m_sourceCopies += curve.samples != nullptr ? 1 : 0;
        curve.style = curveStyle(m_publication);
        curve.section = CurvePresentation::sourceSection(m_publication.snapshot.waveX(),
                { m_publication.frequencyMinimum, m_publication.frequencyMaximum },
                m_publication.snapshot.zeroIndex(), m_publication.snapshot.oneIndex());
    }
    if (previousStatus != m_publication.status || m_preparationRequests + m_preparedReads == 1) {
        reportUnavailable();
    }
    return curve;
}

bool Spectrum2DModel::prepareSpectrum(const CompletedGraphicRound& round) {
    const auto& morph = round.morph;
    const auto columns = m_publication.status == SpectrumGraphicSource::Status::UnsupportedDrawWave
            ? std::shared_ptr<const GraphicProductsSource::Columns> {} : round.columns;
    const int index = columns != nullptr && round.displayProgress
            ? SpectrumGraphicSource::displayedColumnIndex(*round.displayProgress, columns->records.size()) : -1;
    const int key = morph.midiKey();
    const juce::Range<float> limits { m_publication.frequencyMinimum, m_publication.frequencyMaximum };
    if (m_prepared != nullptr && columns == m_columns && index == m_columnIndex
            && key == m_prepared->currentMidiKey
            && limits == m_prepared->frequencyLimits && m_publication.amplitudeTension == m_prepared->amplitudeTension
            && (columns != nullptr || m_prepared->magnitude == m_publication.magnitude)) {
        return false;
    }

    auto prepared = std::make_shared<Spectrum2DPresentation::Prepared>();
    prepared->currentMidiKey = key;
    prepared->magnitude = columns != nullptr ? columns->magnitude : m_publication.magnitude;
    prepared->phaseScale = columns != nullptr ? columns->phaseScale : m_publication.phaseScale;
    prepared->amplitudeTension = static_cast<float>(m_publication.amplitudeTension);
    prepared->frequencyLimits = limits;
    copyRamp(key, prepared->currentHarmonicRamp);
    if (index >= 0) {
        copyColumn(*prepared, *columns, index);
    }
    m_firstColumnSize = columns != nullptr && !columns->records.empty() ? columns->records.front().count : 0;
    m_hoverHarmonicCount = index >= 0 ? m_logRegions.getRegion(prepared->selectedMidiKey).size() : 0;
    m_columns = columns;
    m_columnIndex = index;
    m_prepared = std::move(prepared);
    ++m_spectrumPublications;
    return true;
}

void Spectrum2DModel::copyColumn(Spectrum2DPresentation::Prepared& prepared,
                                 const GraphicProductsSource::Columns& columns, int index) {
    const auto& record = columns.records[static_cast<std::size_t>(index)];
    const auto first = columns.samples.begin() + static_cast<std::ptrdiff_t>(record.offset);
    prepared.column.assign(first, first + record.count);
    // Keep the raw key for original scale-label eligibility; only ramp lookup falls back.
    prepared.selectedMidiKey = record.midiKey;
    copyRamp(record.midiKey < 0 ? prepared.currentMidiKey : record.midiKey, prepared.harmonicRamp);
    ++m_columnCopies;
    m_copiedColumnValues += prepared.column.size();
}

void Spectrum2DModel::copyRamp(int key, std::vector<float>& destination) {
    destination = m_products->harmonicRamp(key);
    ++m_rampCopies;
    m_copiedRampValues += destination.size();
}

void Spectrum2DModel::reportUnavailable() {
    QString message;
    using Status = SpectrumGraphicSource::Status;
    switch (m_publication.status) {
        case Status::MissingMesh:
        case Status::SourceUnavailable:
            message = tr("Cannot display the selected spectrum curve: its authored source is unavailable.");
            break;
        case Status::GuidesUnavailable:
            message = tr("Cannot display the selected spectrum curve: a referenced guide is unavailable.");
            break;
        case Status::UnsupportedDrawWave:
            message = tr("The sample spectrum curve is not migrated yet; a synth curve is not substituted for it.");
            break;
        default:
            return;
    }
    const auto request = m_preparationRequests;
    QMetaObject::invokeMethod(this, [this, message, request] {
        if (m_preparationRequests == request) {
            Q_EMIT errorOccurred(message);
        }
    }, Qt::QueuedConnection);
}

}
