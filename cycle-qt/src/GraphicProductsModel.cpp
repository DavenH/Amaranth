#include <algorithm>
#include <array>
#include <utility>

#include <QMetaObject>
#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <App/TimeGraphicSource.h>
#include <Audio/OscillatorLayerState.h>
#include <Audio/SynthAudioSource.h>
#include <Util/CycleEnums.h>
#include <Util/LogRegions.h>

#include "GraphicProductsModel.h"
#include "domain/MorphDragState.h"

namespace CycleQt {

GraphicProductsModel::GraphicProductsModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject          (parent)
    ,   m_unisonRevision (engine.audioSource().getUnison().revision())
    ,   m_observedMorph  (engine.morphDocument().snapshot())
    ,   m_graphics       (std::make_shared<GraphicProductsSource>(engine.repository()))
    ,   m_engine         (engine)
    ,   m_session        (session)
    ,   m_settings       (engine.repository().get<Settings>("Settings")) {
    setObjectName(QStringLiteral("graphicProductsModel"));
    m_resizeTimer.setSingleShot(true);
    m_resizeTimer.setInterval(200);
    connect(&m_resizeTimer, &QTimer::timeout, this, [this] { queueRefresh(Refresh::All); });
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
    cacheLogRegion(m_observedMorph.midiKey());
    refreshTimeSurfaceState();
}

GraphicProductsModel::~GraphicProductsModel() {
    m_retiring = true;
    resetDisplayProgressSource();
    m_completion.retire();
    m_sessionSubscription.reset();
    m_meshSubscription.reset();
    const bool restore = std::exchange(m_morphDetailApplied, false);
    TimeGraphicSource graphics(m_engine.repository());
    m_session.morphDrag().retire([restore, graphics]() mutable {
        if (restore) {
            graphics.setParameterDetail(false);
        }
    });
}

void GraphicProductsModel::restoreMorphDetail() {
    if (std::exchange(m_morphDetailApplied, false)) {
        TimeGraphicSource(m_engine.repository()).setParameterDetail(false);
    }
}

void GraphicProductsModel::morphGestureChanged() {
    if (m_session.morphDrag().pending()) {
        scheduleRefresh();
    }
}

bool GraphicProductsModel::timeDetailReduced() const {
    return TimeGraphicSource(m_engine.repository()).parameterDetailReduced();
}

bool GraphicProductsModel::isSettled() const {
    return !m_refreshQueued && m_refreshDepth == 0 && m_pending.empty() && !m_positionPending && !m_pendingPlayback
            && !m_session.morphDrag().pending() && !m_morphRefreshPending;
}

qulonglong GraphicProductsModel::scratchPreparationRevision() const {
    return m_graphics->counts().envelopes[LayerGroups::GroupScratch];
}

qulonglong GraphicProductsModel::authoredInputPreparationRevision() const {
    return m_graphics->authoredInputPreparationRevision();
}

qulonglong GraphicProductsModel::envelopePreparationRevision(int group) const {
    const auto& counts = m_graphics->counts().envelopes;
    return juce::isPositiveAndBelow(group, static_cast<int>(counts.size()))
            ? counts[static_cast<std::size_t>(group)] : 0;
}

qulonglong GraphicProductsModel::guideEnvelopePreparationRevision(int group) const {
    return m_graphics->guideEnvelopePreparationRevision(group);
}

void GraphicProductsModel::setPreparationWidth(int width) {
    width = std::max(0, width);
    if (width == m_width) {
        return;
    }
    m_width = width;
    if (m_publication.columns == nullptr) {
        queueRefresh(Refresh::All);
    } else {
        m_resizeTimer.start();
    }
    Q_EMIT changed();
}

bool GraphicProductsModel::morphNeedsPreparation(const CycleMorphDocument::Snapshot& next) const {
    if (next.primaryAxis != m_observedMorph.primaryAxis) {
        return true;
    }
    const std::array<int, 4> dimensions { Vertex::Time, Vertex::Red, Vertex::Blue, CycleMorphDocument::panDimension };
    const int stage = m_settings.getGlobalSetting(AppSettings::ViewStage);
    for (size_t index = 0; index < dimensions.size(); ++index) {
        if (next.values[index] != m_observedMorph.values[index]
                && CycleMorphDocument::requiresGraphicGridRefresh(dimensions[index], next.primaryAxis, stage)) {
            return true;
        }
    }
    return false;
}

void GraphicProductsModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_completion.invalidate();
        m_notifications = {};
        m_morphRefreshPending = false;
        m_pending = {};
        m_graphics->resetDocumentDetail();
        const QPointer<GraphicProductsModel> alive(this);
        restoreMorphDetail();
        if (!alive) {
            return;
        }
        m_resizeTimer.stop();
        m_pendingPlayback.reset();
        m_timeLayersDirty = true;
        m_observedMorph = m_engine.morphDocument().snapshot();
        m_unisonRevision = m_engine.audioSource().getUnison().revision();
        m_positionPending = true;
        queueRefresh(Refresh::All);
        return;
    }
    if ((changes & PresetSession::StateChanged) != 0
            && m_settings.getDocumentSettingValue(DocSettings::TimeSurfaceStyle) != m_timeSurfaceStyle) {
        scheduleRefresh();
    }
    if ((changes & PresetSession::SpectrumDomainChanged) != 0) {
        m_pending.selectDisplayMode();
        scheduleRefresh();
    }
    if ((changes & PresetSession::TimeLayerActiveChanged) != 0) {
        queueLayerEdit(LayerGroups::GroupTime, OscillatorLayerState::Edit::Active);
    }
    if ((changes & PresetSession::MagnitudeLayerActiveChanged) != 0) {
        queueLayerEdit(LayerGroups::GroupSpect, OscillatorLayerState::Edit::Active);
    }
    if ((changes & PresetSession::PhaseLayerActiveChanged) != 0) {
        queueLayerEdit(LayerGroups::GroupPhase, OscillatorLayerState::Edit::Active);
    }
    if ((changes & PresetSession::SpectralLayerModeChanged) != 0) {
        queueLayerEdit(LayerGroups::GroupSpect, OscillatorLayerState::Edit::Mode);
    }
    if ((changes & PresetSession::MorphChanged) != 0) {
        const auto next = m_engine.morphDocument().snapshot();
        if (morphNeedsPreparation(next)) {
            queueRefresh(Refresh::All);
        }
        if (next.primaryPositionChangedFrom(m_observedMorph)) {
            m_pendingPlayback = Cycle::Rasterization::GraphicPlaybackPreparation::capture(
                    m_engine.repository(), m_pending.changesScratchInputs());
        }
        m_observedMorph = next;
        m_positionPending = true;
        scheduleRefresh();
    }
    if ((changes & PresetSession::GeometryChanged) != 0) {
        queueRefresh(Refresh::Unison);
    }
    if ((changes & PresetSession::TimeLayerParameterGraphicsChanged) != 0) {
        queueRefresh(Refresh::Unison);
    }
    if ((changes & (PresetSession::MagnitudeLayerParameterGraphicsChanged
            | PresetSession::PhaseLayerParameterGraphicsChanged)) != 0) {
        queueRefresh(Refresh::Spectrum);
    }
    if ((changes & PresetSession::UnisonChanged) != 0) {
        const auto revision = m_engine.audioSource().getUnison().revision();
        if (revision != m_unisonRevision) {
            m_unisonRevision = revision;
            queueRefresh(Refresh::Unison);
        }
    }
    if ((changes & PresetSession::OscillatorChanged) != 0) {
        queueRefresh(Refresh::Oscillator);
    }
    if ((changes & (PresetSession::EqualizerChanged | PresetSession::WaveshaperChanged
            | PresetSession::IrModellerChanged)) != 0) {
        queueRefresh(Refresh::Effects);
    }
    if ((changes & PresetSession::EnvelopeGraphicGlobalChanged) != 0) {
        queueRefresh(Refresh::All);
    } else if ((changes & PresetSession::EnvelopeGraphicChanged) != 0) {
        queueEnvelope(m_settings.getGlobalSetting(AppSettings::CurrentEnvGroup));
    }
}

void GraphicProductsModel::requestPlaybackPosition() {
    m_pendingPlayback = Cycle::Rasterization::GraphicPlaybackPreparation::capture(
            m_engine.repository(), m_pending.changesScratchInputs());
    m_positionPending = true;
    scheduleRefresh();
}

void GraphicProductsModel::setDisplayProgressSource(QObject& owner, DisplayProgressReader reader) {
    if (m_retiring) {
        return;
    }
    Q_ASSERT(owner.thread() == thread());
    disconnect(m_displayProgressRetirement);
    m_displayProgressOwner = &owner;
    m_displayProgressReader = std::move(reader);
    m_displayProgressRetirement = connect(&owner, &QObject::destroyed, this, [this] {
        // QPointer is already null here; this is the current direct connection.
        resetDisplayProgressSource();
    }, Qt::DirectConnection);
    m_completion.invalidate();
    requestAuthoredRefresh();
}

void GraphicProductsModel::clearDisplayProgressSource(QObject& owner) {
    if (m_displayProgressOwner == &owner) {
        resetDisplayProgressSource();
    }
}

void GraphicProductsModel::resetDisplayProgressSource() {
    disconnect(m_displayProgressRetirement);
    m_displayProgressRetirement = {};
    m_displayProgressReader = {};
    m_displayProgressOwner.clear();
    m_completion.invalidate();
    if (!m_retiring) {
        requestAuthoredRefresh();
    }
}

std::unique_ptr<GraphicCompletion::Subscription> GraphicProductsModel::subscribeAuthored(
        QObject& owner, GraphicCompletion::Callback prepare, GraphicCompletion::Callback publish,
        GraphicCompletion::Phase phase) {
    return m_completion.subscribe(owner, std::move(prepare), std::move(publish), phase);
}

void GraphicProductsModel::requestAuthoredRefresh() {
    scheduleRefresh();
}

bool GraphicProductsModel::isCurrentRound(const GraphicCompletion::Round& round) const {
    return m_completion.current(round);
}

GraphicCompletion::Round GraphicProductsModel::completedPublication() const {
    return m_completion.completed();
}

void GraphicProductsModel::processingStageChanged() {
    m_resizeTimer.stop();
    m_pending.requireAuthoredInputs();
    scheduleRefresh();
}

void GraphicProductsModel::layerChanged(int group, int, MeshLibrary::ChangeCause cause, int sourceGroup) {
    if (cause == MeshLibrary::ChangeCause::ScratchRoute) {
        if (sourceGroup == LayerGroups::GroupTime) {
            queueRefresh(Refresh::Unison);
        } else if (sourceGroup == LayerGroups::GroupSpect || sourceGroup == LayerGroups::GroupPhase) {
            queueRefresh(Refresh::Spectrum);
        }
    } else {
        ownerChanged(group, cause);
    }
}

void GraphicProductsModel::layerAdded(int group, int, MeshLibrary::ChangeCause cause) {
    ownerChanged(group, cause);
}

void GraphicProductsModel::layerRemoved(int group, int, MeshLibrary::ChangeCause cause) {
    if (cause != MeshLibrary::ChangeCause::PreparedMembership) {
        // A removal remains a content edit when the surviving selection changes.
        ownerChanged(group);
    }
}

void GraphicProductsModel::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause cause) {
    ownerChanged(group, cause);
}

void GraphicProductsModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    const auto& target = change.target;
    auto& library = m_engine.repository().get<MeshLibrary>("MeshLibrary");
    if (target.generation != library.getLoadGeneration()) {
        return;
    }
    if (target.group == LayerGroups::GroupIrModeller) {
        if (library.isCurrentLayerTarget(target)) {
            if (change.irDetailReduced) {
                m_pending.addIrDetail(target, *change.irDetailReduced);
            }
            if (change.irSourceRequested) {
                m_pending.addIrSource(target);
            }
            if (change.irDetailReduced || change.irSourceRequested) {
                scheduleRefresh();
            }
        }
        return;
    }
    if (target.group == LayerGroups::GroupGuideCurve && change.removedGuideIndex >= 0) {
        m_pending.removeGuideChannel(change.removedGuideIndex);
    }
    if (change.graphics == PresetSession::SourceLayerRefresh::Graphics::None) {
        return;
    }
    if (change.graphics == PresetSession::SourceLayerRefresh::Graphics::Global) {
        queueRefresh(Refresh::Unison);
    } else if (target.group >= LayerGroups::GroupVolume && target.group <= LayerGroups::GroupScratch) {
        m_pending.addEnvelope(target, change.graphics == PresetSession::SourceLayerRefresh::Graphics::EnvelopeDelegate
                ? GraphicProductsSource::EnvelopeOrigin::Delegate : GraphicProductsSource::EnvelopeOrigin::LayerDependency);
        scheduleRefresh();
    } else if (!library.isLayerTarget(target)) {
        return;
    } else if (target.group == LayerGroups::GroupGuideCurve) {
        queueGuide(target.layer);
    } else {
        ownerChanged(target.group);
    }
}

void GraphicProductsModel::ownerChanged(int group, MeshLibrary::ChangeCause cause) {
    // The prepared command publishes its explicit refresh after storage callbacks.
    if (cause == MeshLibrary::ChangeCause::PreparedMembership || cause == MeshLibrary::ChangeCause::PreparedContent) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::Preview) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::LocalContent
            && (group == LayerGroups::GroupTime || group == LayerGroups::GroupSpect || group == LayerGroups::GroupPhase)) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::Selection) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::EmptyAppend
            && (group == LayerGroups::GroupTime || group == LayerGroups::GroupSpect || group == LayerGroups::GroupPhase)) {
        if (group == LayerGroups::GroupTime) {
            m_timeLayersDirty = true;
        }
        scheduleRefresh();
        return;
    }
    if (group >= LayerGroups::GroupVolume && group <= LayerGroups::GroupScratch) {
        queueEnvelope(group);
    } else if (group == LayerGroups::GroupTime) {
        m_timeLayersDirty = true;
        queueRefresh(Refresh::Unison);
    } else if (group == LayerGroups::GroupSpect || group == LayerGroups::GroupPhase) {
        queueRefresh(Refresh::Spectrum);
    } else if (group == LayerGroups::GroupGuideCurve) {
        queueGuide();
    } else if (group == LayerGroups::GroupWaveshaper) {
        queueRefresh(Refresh::Effects);
    }
}

void GraphicProductsModel::queueRefresh(Refresh kind) {
    m_pending.add(kind);
    scheduleRefresh();
}

void GraphicProductsModel::queueLayerEdit(int group, OscillatorLayerState::Edit edit) {
    if (group == LayerGroups::GroupTime) {
        m_timeLayersDirty = true;
    }
    if (m_engine.repository().get<OscillatorLayerState>("OscillatorLayerState").shouldRefreshGraphics(group, edit)) {
        queueRefresh(group == LayerGroups::GroupTime ? Refresh::Unison : Refresh::Spectrum);
    } else {
        scheduleRefresh();
    }
}

void GraphicProductsModel::queueEnvelope(int group) {
    m_pending.addEnvelope(group);
    scheduleRefresh();
}

void GraphicProductsModel::queueGuide(int channel) {
    if (channel < 0) {
        m_pending.addGuide();
    } else {
        m_pending.addGuide(channel);
    }
    scheduleRefresh();
}

GraphicPreparationObservation::Handle GraphicProductsModel::preparationObservation() const {
    auto observation = m_observation;
    if (observation) {
        const auto morph = m_engine.morphDocument().snapshot();
        observation.facts.morphGeneration = morph.generation;
        observation.facts.loadGeneration = m_engine.repository().get<MeshLibrary>("MeshLibrary").getLoadGeneration();
        observation.facts.width = m_width;
        observation.facts.viewStage = m_settings.getGlobalSettingValue(AppSettings::ViewStage);
        observation.facts.primaryAxis = morph.primaryAxis;
    }
    return observation;
}

void GraphicProductsModel::scheduleRefresh() {
    if (m_retiring || m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    GraphicPreparationObservation::mark(preparationObservation(), GraphicPreparationObservation::Phase::Queue);
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refresh();
    }, Qt::QueuedConnection);
}

bool GraphicProductsModel::applyMorphDetail() {
    const auto morph = m_session.morphDrag().take();
    if (morph.refresh) {
        m_pending.add(Refresh::All);
        m_morphRefreshPending = true;
    }
    if (morph.detail == 0) {
        return true;
    }
    auto& library = m_engine.repository().get<MeshLibrary>("MeshLibrary");
    const auto load = library.getLoadGeneration();
    const auto generation = m_engine.morphDocument().snapshot().generation;
    const int stage = m_settings.getGlobalSetting(AppSettings::ViewStage);
    const int sample = m_settings.getGlobalSetting(AppSettings::DrawWave);
    m_morphDetailApplied = morph.detail < 0;
    const QPointer<GraphicProductsModel> alive(this);
    TimeGraphicSource(m_engine.repository()).setParameterDetail(m_morphDetailApplied);
    if (!alive) {
        return false;
    }
    if (load != library.getLoadGeneration() || generation != m_engine.morphDocument().snapshot().generation
            || stage != m_settings.getGlobalSetting(AppSettings::ViewStage)
            || sample != m_settings.getGlobalSetting(AppSettings::DrawWave)
            || m_refreshQueued || m_session.morphDrag().pending()) {
        scheduleRefresh();
        return false;
    }
    return true;
}

void GraphicProductsModel::refresh() {
    if (m_retiring) {
        return;
    }
    const auto observation = preparationObservation();
    const GraphicPreparationObservation::Span drain(observation, GraphicPreparationObservation::Phase::Drain);
    // Publication observers may deliver queued successor rounds before unwinding.
    ++m_refreshDepth;
    const QPointer<GraphicProductsModel> survivingDetail(this);
    const bool detailApplied = [&] {
        const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::Detail);
        return applyMorphDetail();
    }();
    if (!detailApplied) {
        if (survivingDetail) {
            --m_refreshDepth;
        }
        return;
    }
    const auto pending = std::exchange(m_pending, GraphicProductsSource::Request {});
    const auto playback = std::exchange(m_pendingPlayback, std::nullopt);
    const bool position = std::exchange(m_positionPending, false);
    const bool morphRefresh = std::exchange(m_morphRefreshPending, false);
    const auto previous = m_publication.columns;
    const auto previousTime = m_publication.timeColumns;
    const auto previousStatus = m_publication.status;
    std::optional<GraphicProductsSource::IrRawReceipt> irRaw;
    if (!pending.empty()) {
        const auto graphics = m_graphics;
        const QPointer<GraphicProductsModel> preparing(this);
        auto preparation = graphics->prepareRound(m_width, pending, observation);
        if (!preparing) {
            return;
        }
        m_publication = std::move(preparation.publication);
        irRaw = preparation.irRaw;
    }
    if (playback.has_value()) {
        Cycle::Rasterization::GraphicPlaybackPreparation::applySeeds(m_engine.repository(), *playback);
    }
    const bool columns = previous != m_publication.columns || previousStatus != m_publication.status;
    const bool timeColumns = previousTime != m_publication.timeColumns;
    const bool timeState = refreshTimeSurfaceState();
    if (columns || timeColumns) {
        ++m_generation;
        if (timeColumns) {
            cachePublication();
        } else {
            cacheColumnKeys(m_publication.columns.get());
            cacheLogRegion(m_observedMorph.midiKey());
        }
        reportUnavailable();
    } else if (position) {
        cacheLogRegion(m_observedMorph.midiKey());
    }
    m_notifications.columns |= columns;
    m_notifications.timeColumns |= timeColumns;
    m_notifications.timeState |= timeState;
    m_notifications.playback |= playback.has_value();
    m_notifications.position |= position;
    m_notifications.morphRefresh |= morphRefresh;
    const QPointer<GraphicProductsModel> alive(this);
    auto round = completedRound(columns, timeColumns, position, playback.has_value(), morphRefresh);
    round.irRaw = irRaw;
    const auto delivery = [&] {
        const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::Cohort);
        return m_completion.prepare(std::move(round));
    }();
    if (!alive) {
        return;
    }
    {
        const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::Publication);
        publishCompleted(delivery);
    }
    if (!alive) {
        return;
    }
    --m_refreshDepth;
    if (isSettled()) {
        Q_EMIT preparationSettled();
    }
}

void GraphicProductsModel::publishCompleted(const GraphicCompletion::Delivery& delivery) {
    const QPointer<GraphicProductsModel> alive(this);
    const auto current = [&] { return alive && m_completion.current(delivery.round()); };
    if (current() && std::exchange(m_notifications.columns, false)) {
        Q_EMIT columnsChanged();
    }
    if (current() && std::exchange(m_notifications.timeColumns, false)) {
        Q_EMIT timeColumnsChanged();
    }
    if (current() && std::exchange(m_notifications.timeState, false)) {
        Q_EMIT timeSurfaceStateChanged();
    }
    if (current() && std::exchange(m_notifications.playback, false)) {
        Q_EMIT playbackPositionPublished();
    }
    if (current() && std::exchange(m_notifications.position, false)) {
        Q_EMIT positionChanged();
    }
    if (current() && std::exchange(m_notifications.morphRefresh, false)) {
        Q_EMIT morphRefreshPublished();
    }
    if (current()) {
        Q_EMIT changed();
    }
    if (current()) {
        m_completion.publish(delivery);
    }
}

CompletedGraphicRound GraphicProductsModel::completedRound(bool columns, bool timeColumns, bool position,
                                                         bool playback, bool morphRefresh) const {
    CompletedGraphicRound facts;
    facts.morph = m_observedMorph;
    if (m_displayProgressOwner && m_displayProgressReader) {
        facts.displayProgress = m_displayProgressReader();
    }
    facts.loadGeneration = m_engine.repository().get<MeshLibrary>("MeshLibrary").getLoadGeneration();
    facts.authoredInputRevision = authoredInputPreparationRevision();
    for (std::size_t index = 0; index < facts.envelopeRevisions.size(); ++index) {
        facts.envelopeRevisions[index] = envelopePreparationRevision(static_cast<int>(index));
        facts.guideEnvelopeRevisions[index] = guideEnvelopePreparationRevision(static_cast<int>(index));
    }
    facts.columns = m_publication.columns;
    facts.timeColumns = m_publication.timeColumns;
    facts.status = m_publication.status;
    facts.columnsChanged = columns;
    facts.timeColumnsChanged = timeColumns;
    facts.positionChanged = position;
    facts.playbackPosition = playback;
    facts.morphRefresh = morphRefresh;
    return facts;
}

void GraphicProductsModel::cacheLogRegion(int key) {
    if (m_logRegions.find(key) != m_logRegions.end()) {
        return;
    }
    const auto ramp = m_engine.repository().get<LogRegions>("LogRegions").getRegion(key);
    m_logRegions.emplace(key, std::vector<float>(ramp.get(), ramp.get() + ramp.size()));
    ++m_rampCopies;
}

void GraphicProductsModel::cacheColumnKeys(const GraphicProductsSource::NumericColumns* columns) {
    if (columns == nullptr) {
        return;
    }
    for (const auto& record : columns->records) {
        if (record.midiKey >= 0) {
            cacheLogRegion(record.midiKey);
        }
    }
}

void GraphicProductsModel::cachePublication() {
    m_logRegions.clear();
    cacheColumnKeys(m_publication.columns.get());
    cacheColumnKeys(m_publication.timeColumns.get());
    cacheLogRegion(m_observedMorph.midiKey());
}

bool GraphicProductsModel::refreshTimeSurfaceState() {
    bool changed = false;
    if (std::exchange(m_timeLayersDirty, false)) {
        int visits = 0;
        const int active = m_engine.repository().get<OscillatorLayerState>("OscillatorLayerState")
                .activeCount(LayerGroups::GroupTime, &visits);
        m_timeLayerVisits += visits;
        changed = active != m_activeTimeLayers;
        m_activeTimeLayers = active;
    }
    const int style = m_settings.getDocumentSettingValue(DocSettings::TimeSurfaceStyle);
    changed |= style != m_timeSurfaceStyle;
    m_timeSurfaceStyle = style;
    return changed;
}

const std::vector<float>& GraphicProductsModel::harmonicRamp(int key) const {
    static const std::vector<float> empty;
    const auto found = m_logRegions.find(key);
    return found != m_logRegions.end() ? found->second : empty;
}

void GraphicProductsModel::reportUnavailable() {
    QString message;
    using Status = GraphicProductsSource::Status;
    switch (m_publication.status) {
        case Status::SourceUnavailable:
            message = tr("Cannot display processed graphics: a participating source is unavailable.");
            break;
        case Status::GuidesUnavailable:
            message = tr("Cannot display processed graphics: a referenced guide curve is unavailable.");
            break;
        case Status::UnsupportedDrawWave:
            message = tr("Sample graphic preparation is not migrated yet; a synth display is not substituted for it.");
            break;
        default:
            return;
    }
    const auto status = m_publication.status;
    const auto generation = m_generation;
    QMetaObject::invokeMethod(this, [this, message, status, generation] {
        if (m_publication.status == status && m_generation == generation) {
            Q_EMIT errorOccurred(message);
        }
    }, Qt::QueuedConnection);
}

}
