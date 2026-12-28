#include <utility>

#include <QMetaObject>
#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/CycleMorphDocument.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/EnvelopeCurvePresentation.h>
#include <Util/CycleEnums.h>

#include "EnvelopeCurveModel.h"
#include "GraphicProductsModel.h"
#include "domain/NumericWaveformSnapshot.h"

namespace CycleQt {
namespace {
    juce::String durationTickText(float seconds, int) {
        return EnvelopeCurvePresentation::durationText(seconds);
    }
}

EnvelopeCurveModel::EnvelopeCurveModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        EnvelopeCurveModel (engine, session, nullptr, parent) {
}

EnvelopeCurveModel::EnvelopeCurveModel(CycleEngineBootstrap& engine, PresetSession& session,
                                     GraphicProductsModel& products, QObject* parent) :
        EnvelopeCurveModel (engine, session, &products, parent) {
}

EnvelopeCurveModel::EnvelopeCurveModel(CycleEngineBootstrap& engine, PresetSession& session,
                                     GraphicProductsModel* products, QObject* parent) :
        QObject      (parent)
    ,   m_products   (products)
    ,   m_graphics   (engine.repository())
    ,   m_tagCapture (engine.repository())
    ,   m_source     (EnvelopeCurvePresentation::viewport(), this)
    ,   m_engine     (engine)
    ,   m_library    (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_settings   (engine.repository().get<Settings>("Settings")) {
    setObjectName(QStringLiteral("envelopeCurveModel"));
    m_sessionSubscription = session.subscribe(*this);
    m_morphSubscription = engine.morphDocument().subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    if (products != nullptr) {
        m_completionSubscription = products->subscribeAuthored(*this,
                [this](const Round& round) { prepareCompleted(round); },
                [this](const Round& round) { publishCompleted(round); });
        connect(products, &GraphicProductsModel::preparationSettled, this, [this] {
            if (isSettled()) {
                Q_EMIT preparationSettled();
            }
        });
        connect(products, &QObject::destroyed, this, [this] {
            m_completionSubscription.reset();
            m_notice.reset();
            m_products = nullptr;
            const QPointer<EnvelopeCurveModel> alive(this);
            publishChanges(m_source.installState(m_source.state()), {}, false);
            if (!alive) {
                return;
            }
            if (m_waitingCanonical) {
                if (m_preparedRead && m_preparedRead->completeOnFailure) {
                    rejectPrepared();
                } else {
                    queueRefresh(Prepare);
                }
            } else {
                scheduleRefresh();
            }
        });
    }
    if (products != nullptr && !products->isSettled()) {
        queueRefresh(Prepare | Fit);
    } else {
        prepareCurve(true);
    }
}

EnvelopeCurveModel::~EnvelopeCurveModel() {
    m_completionSubscription.reset();
}

GraphicProductsModel* EnvelopeCurveModel::products() const { return m_products; }

bool EnvelopeCurveModel::isSettled() const {
    return !m_refreshing && (m_pending & (Prepare | Prepared)) == 0
            && (!m_products || m_products->isSettled());
}

bool EnvelopeCurveModel::retainedDisplayCurrent() const {
    return m_displayMesh != nullptr && m_publication.group == m_graphics.currentGroup()
            && m_library.isCurrentLayerTarget(m_publication.target)
            && m_library.getEffectiveMesh(m_publication.group) == m_displayMesh
            && m_graphics.isRoleBoundTo(m_publication.group, m_displayMesh);
}

void EnvelopeCurveModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == LayerGroups::GroupGuideCurve && change.removedGuideIndex >= 0
            && change.target.generation == m_library.getLoadGeneration()) {
        m_forceTagCapture = true;
        queueRefresh(Tags);
    }
    if (change.target.group != m_graphics.currentGroup() || !m_library.isCurrentLayerTarget(change.target)) {
        return;
    }
    if (change.bindingPrepared || change.graphics != PresetSession::SourceLayerRefresh::Graphics::None) {
        m_forceTagCapture = true;
        queuePrepared({ change.target, m_library.getEffectiveMesh(change.target.group) }, !change.bindingPrepared);
    }
}

void EnvelopeCurveModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        queueRefresh(Prepare | Fit);
        return;
    }
    if ((changes & PresetSession::EnvelopeChanged) != 0) {
        const int group = m_graphics.currentGroup();
        queueRefresh(selectionChanged(group) ? Prepare | Fit : Metadata);
    }
    if ((changes & PresetSession::OscillatorChanged) != 0
            && m_engine.audioSource().getVoiceLengthSeconds() != m_publication.duration.voiceLengthSeconds) {
        queueRefresh(Metadata);
    }
}

void EnvelopeCurveModel::vertexDisplayChanged() {
    // Text changes also apply to retained paint while authored preparation waits.
    m_publication.drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    auto tags = m_source.curveGuideTags();
    tags.rawPointSize = m_settings.getGlobalSetting(AppSettings::PointSizeScale);
    m_source.publishLayers(m_source.layers(), { m_source.state().active, m_publication.drawScales }, readMetadata(), tags);
}

void EnvelopeCurveModel::processingStageChanged() {
    const int group = m_graphics.currentGroup();
    const auto target = m_library.currentLayerTarget(group);
    const QPointer<EnvelopeCurveModel> alive(this);
    m_forceTagCapture = true;
    queuePrepared({ target, m_library.getEffectiveMesh(group), 0, true }, true);
    if (alive && m_waitingCanonical && m_preparedRead && m_preparedRead->completeOnFailure) {
        Q_EMIT preparationInvalidated();
    }
}

void EnvelopeCurveModel::morphChanged(const CycleMorphDocument::Change& change) {
    // Playback's original quiet control update reuses the prepared Envelope
    // while simulating its cursor. Ordinary Red/Blue input still prepares it.
    const bool coordinate = (change.touched & (CycleMorphDocument::Red | CycleMorphDocument::Blue)) != 0;
    if (coordinate && !change.quietControl
            && (change.snapshot.value(Vertex::Red) != m_red || change.snapshot.value(Vertex::Blue) != m_blue)) {
        queueRefresh(Prepare);
    }
}

bool EnvelopeCurveModel::selectionChanged(int group) const {
    if (!juce::isPositiveAndBelow(group, m_library.getNumGroups())) {
        return group != m_publication.group;
    }
    return group != m_publication.group || m_library.getCurrentIndex(group) != m_publication.layer
            || m_library.getCurrentLayer(group).mutationStamp != m_selectedSlotStamp;
}

void EnvelopeCurveModel::layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int) {
    if (cause == MeshLibrary::ChangeCause::ScratchRoute || group != m_graphics.currentGroup()
            || !juce::isPositiveAndBelow(group, m_library.getNumGroups())) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::PreparedMembership || cause == MeshLibrary::ChangeCause::PreparedContent) {
        m_forceTagCapture = true;
        return;
    }
    const bool selectionHasChanged = cause == MeshLibrary::ChangeCause::Selection || selectionChanged(group);
    if (index == m_library.getCurrentIndex(group) || selectionHasChanged) {
        queueRefresh(Prepare | (selectionHasChanged ? Fit : 0u));
    }
}

void EnvelopeCurveModel::effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) {
    if (group != m_graphics.currentGroup() || !juce::isPositiveAndBelow(group, m_library.getNumGroups())) {
        return;
    }
    m_forceTagCapture = true;
    if (cause == MeshLibrary::ChangeCause::Preview) {
        if (mesh == m_library.getEffectiveMesh(group)) {
            queuePrepared({ m_library.currentLayerTarget(group), mesh });
        }
        return;
    }
    if (cause == MeshLibrary::ChangeCause::PreparedMembership || cause == MeshLibrary::ChangeCause::PreparedContent) {
        return;
    }
    // Neither pointer equality nor a slot stamp proves geometry is unchanged.
    // The selected owner's notification is the content invalidation boundary.
    queueRefresh(Prepare | (selectionChanged(group) ? Fit : 0u));
}

void EnvelopeCurveModel::queueRefresh(unsigned requests) {
    if ((requests & Prepare) != 0) {
        m_waitingCanonical = false;
        m_preparedRead.reset();
    }
    m_pending |= requests;
    const QPointer<EnvelopeCurveModel> alive(this);
    if ((requests & Prepare) != 0 || ((requests & Prepared) != 0 && !retainedDisplayCurrent())) {
        Q_EMIT preparationInvalidated();
    }
    if (alive) {
        scheduleRefresh();
    }
}

void EnvelopeCurveModel::queuePrepared(PreparedRead read, bool waitForCanonical) {
    // A completed read cannot replace an explicit source preparation already queued.
    if ((m_pending & (Prepare | Fit)) != 0) {
        if (!retainedDisplayCurrent()) {
            Q_EMIT preparationInvalidated();
        }
        return;
    }
    if (waitForCanonical && !m_products) {
        if (read.completeOnFailure) {
            rejectPrepared();
        } else {
            queueRefresh(Prepare);
        }
        return;
    }
    m_waitingCanonical = waitForCanonical;
    if (m_waitingCanonical && m_products) {
        read.envelopeRevision = m_products->envelopePreparationRevision(read.target.group);
    }
    m_preparedRead = read;
    queueRefresh(Prepared);
}

void EnvelopeCurveModel::scheduleRefresh() {
    if (m_refreshing || m_pending == 0) {
        return;
    }
    if (m_products && ((m_pending & (Prepare | Prepared)) != 0 || !m_products->isSettled())) {
        m_products->requestAuthoredRefresh();
        return;
    }
    if (m_refreshQueued || m_waitingCanonical) {
        return;
    }
    m_refreshQueued = true;
    // Pull after owner listeners finish; the QObject context retires pending delivery.
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        if (m_waitingCanonical || (m_products && (!m_products->isSettled()
                || (m_pending & (Prepare | Prepared)) != 0))) {
            scheduleRefresh();
            return;
        }
        const unsigned pending = std::exchange(m_pending, 0u);
        refresh(pending);
    }, Qt::QueuedConnection);
}

void EnvelopeCurveModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_notice = CompletionNotice { round, m_source.installState(m_source.state()) };
    if (round->morphRefresh) {
        m_pending |= Prepare;
        m_waitingCanonical = false;
        m_preparedRead.reset();
    }
    if (resolveCanonical(round)) {
        refresh(std::exchange(m_pending, 0u), round);
    }
}

void EnvelopeCurveModel::publishCompleted(const Round& round) {
    if (!m_notice || m_notice->round != round || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    const auto notice = std::exchange(m_notice, std::nullopt);
    const QPointer<EnvelopeCurveModel> alive(this);
    m_source.notify(notice->source);
    if (alive && m_products && m_products->isCurrentRound(round) && std::exchange(m_changePending, false)) {
        Q_EMIT changed();
    }
}

bool EnvelopeCurveModel::resolveCanonical(const Round& round) {
    if (m_waitingCanonical) {
        const int group = m_preparedRead ? m_preparedRead->target.group : -1;
        const auto revision = juce::isPositiveAndBelow(group, static_cast<int>(round->envelopeRevisions.size()))
                ? round->envelopeRevisions[static_cast<std::size_t>(group)] : 0;
        if (!m_preparedRead || m_preparedRead->target.group != m_graphics.currentGroup()
                || !m_library.isCurrentLayerTarget(m_preparedRead->target)) {
            if (m_preparedRead && m_preparedRead->completeOnFailure) {
                rejectPrepared(round);
                return false;
            }
            m_preparedRead.reset();
            m_pending &= ~Prepared;
        } else if (revision == m_preparedRead->envelopeRevision) {
            if (m_preparedRead->completeOnFailure) {
                rejectPrepared(round);
                return false;
            }
            // Canonical admission may fail before preparing this new binding.
            // Retain its old owning display until a completed round certifies it.
            return false;
        }
        m_waitingCanonical = false;
    }
    const auto revision = juce::isPositiveAndBelow(m_publication.group, static_cast<int>(round->guideEnvelopeRevisions.size()))
            ? round->guideEnvelopeRevisions[static_cast<std::size_t>(m_publication.group)] : 0;
    if ((m_pending & (Prepare | Prepared)) == 0 && revision != m_guideEnvelopePreparationRevision
            && round->status == GraphicProductsSource::Status::Ready
            && m_publication.group == m_graphics.currentGroup()
            && m_library.isCurrentLayerTarget(m_publication.target)
            && m_graphics.isBoundTo(m_library.getCurrentMesh(m_publication.group))) {
        const auto prepared = m_graphics.preparedCurrent({ m_engine.audioSource().getVoiceLengthSeconds(), 4 });
        m_guideEnvelopePreparationRevision = revision;
        m_forceTagCapture = true;
        if (&prepared.snapshot.intercepts() != &m_publication.snapshot.intercepts()) {
            m_preparedRead = PreparedRead { prepared.target, m_library.getEffectiveMesh(prepared.group) };
            m_pending |= Prepared;
        } else {
            m_pending |= Tags;
        }
    }
    return true;
}

void EnvelopeCurveModel::refresh(unsigned requests, const Round& round) {
    if (requests == Tags) {
        publishChanges(m_source.installState(m_source.state(), captureGuideTags()), round, false);
        return;
    }
    const auto prepared = std::exchange(m_preparedRead, std::nullopt);
    const QPointer<EnvelopeCurveModel> alive(this);
    m_refreshing = true;
    if ((requests & Prepare) != 0) {
        prepareCurve((requests & Fit) != 0, round);
    } else if ((requests & Prepared) != 0 && prepared) {
        readPrepared(*prepared, round);
    } else if ((requests & Metadata) != 0) {
        // Duration is a display fact, not an authored cross-section dependency.
        const bool metadataChanged = m_graphics.updateMetadata(m_publication,
                { m_engine.audioSource().getVoiceLengthSeconds(), 4 });
        if (metadataChanged || (requests & Tags) != 0) {
            publishCurve(m_source.curve(), (requests & Tags) != 0
                    ? std::optional<CurveGuideTagPublication>(captureGuideTags()) : std::nullopt, round);
        }
    }
    if (!alive) {
        return;
    }
    m_refreshing = false;
    scheduleRefresh();
    if (round) {
        return;
    }
    if (isSettled()) {
        Q_EMIT preparationSettled();
    }
}

void EnvelopeCurveModel::prepareCurve(bool fit, const Round& round) {
    const auto morph = round ? round->morph : m_engine.morphDocument().snapshot();
    m_red = morph.value(Vertex::Red);
    m_blue = morph.value(Vertex::Blue);
    ++m_preparationRequests;
    const QPointer<EnvelopeCurveModel> alive(this);
    auto publication = m_graphics.prepareCrossSection(morph.position(),
            { m_engine.audioSource().getVoiceLengthSeconds(), 4 });
    if (alive && (!round || (m_products && m_products->isCurrentRound(round)))) {
        adoptPublication(std::move(publication), fit, round);
    }
}

void EnvelopeCurveModel::readPrepared(const PreparedRead& read, const Round& round) {
    if (auto publication = m_graphics.preparedBinding(read.target, read.expectedMesh,
            { m_engine.audioSource().getVoiceLengthSeconds(), 4 })) {
        adoptPublication(std::move(*publication), false, round);
    } else if (read.completeOnFailure) {
        rejectPrepared(round);
    }
}

void EnvelopeCurveModel::rejectPrepared(const Round& round) {
    m_waitingCanonical = false;
    m_preparedRead.reset();
    m_pending &= ~Prepared;
    m_publication.status = EnvelopeGraphicSource::Status::GuidesUnavailable;
    reportUnavailable(round);
    const QPointer<EnvelopeCurveModel> alive(this);
    publishChanges(m_source.installState(m_source.state()), round, true);
    if (alive && !round) {
        scheduleRefresh();
        if (isSettled()) {
            Q_EMIT preparationSettled();
        }
    }
}

void EnvelopeCurveModel::adoptPublication(EnvelopeGraphicSource::Publication publication, bool fit, const Round& round) {
    if (publication.group != m_graphics.currentGroup()
            || (publication.target.group >= 0 && !m_library.isCurrentLayerTarget(publication.target))) {
        return;
    }
    const bool issueChanged = publication.status != m_publication.status
            || publication.group != m_publication.group || publication.layer != m_publication.layer;
    m_publication = std::move(publication);
    const bool prepared = m_publication.status == EnvelopeGraphicSource::Status::Ready
            || m_publication.status == EnvelopeGraphicSource::Status::Empty;
    m_displayMesh = prepared ? m_library.getEffectiveMesh(m_publication.group) : nullptr;
    if (!retainedDisplayCurrent()) {
        m_displayMesh = nullptr;
    }
    if (round) {
        m_guideEnvelopePreparationRevision = juce::isPositiveAndBelow(m_publication.group,
                static_cast<int>(round->guideEnvelopeRevisions.size()))
                ? round->guideEnvelopeRevisions[static_cast<std::size_t>(m_publication.group)] : 0;
    } else {
        m_guideEnvelopePreparationRevision = m_products ? m_products->guideEnvelopePreparationRevision(m_publication.group) : 0;
    }
    m_selectedSlotStamp = m_publication.status != EnvelopeGraphicSource::Status::InvalidGroup
            ? m_library.getCurrentLayer(m_publication.group).mutationStamp : 0;
    auto curve = numericWaveformSnapshot(m_publication.snapshot, m_publication.active, m_publication.drawScales);
    m_sourceCopies += curve != nullptr ? 1 : 0;
    if (fit && (round ? round->morph.primaryAxis : m_engine.morphDocument().snapshot().primaryAxis) == Vertex::Time) {
        ZoomRect zoom;
        ViewportGeometry::contractToRange(zoom, m_publication.snapshot.waveY());
        m_verticalView = std::make_shared<const VerticalView>(VerticalView { zoom.y, zoom.h });
    }
    if (issueChanged || m_preparationRequests == 1) {
        reportUnavailable(round);
    }
    publishCurve(std::move(curve), captureGuideTags(), round);
}

CurveGuideTagPublication EnvelopeCurveModel::captureGuideTags() {
    CurveGuideTagPublication tags { nullptr, m_settings.getGlobalSetting(AppSettings::PointSizeScale) };
    const bool force = std::exchange(m_forceTagCapture, false);
    if (m_publication.status == EnvelopeGraphicSource::Status::Ready
            || m_publication.status == EnvelopeGraphicSource::Status::Empty) {
        tags.prepared = m_tagCapture.capture(m_publication.snapshot, m_publication.target,
                [this](const Mesh* expected) { return m_graphics.isBoundTo(expected); }, force);
    } else {
        m_tagCapture.clear();
    }
    return tags;
}

CurveMetadata EnvelopeCurveModel::readMetadata() const {
    const auto text = EnvelopeCurvePresentation::durationStyle(m_settings.getGlobalSetting(AppSettings::PointSizeScale));
    NumericAxis axis;
    axis.format = durationTickText;
    axis.text = { text.height, 0.f, text.brightness, text.topOffset };
    axis.multiplier = EnvelopeCurvePresentation::durationSeconds(m_publication.duration.voiceLengthSeconds,
            m_publication.tempoSync, static_cast<float>(m_publication.scale), m_publication.effectiveScale,
            m_publication.duration.beats);
    return { axis, EnvelopeCurvePresentation::horizontalGrid(m_publication.logarithmic), m_verticalView };
}

void EnvelopeCurveModel::publishCurve(std::shared_ptr<const WaveformSnapshot> curve,
                                     std::optional<CurveGuideTagPublication> tags, const Round& round) {
    CurveLayer layer;
    layer.samples = std::move(curve);
    layer.style = m_source.primaryStyle();
    layer.style.bipolar = m_publication.bipolar;
    if (m_publication.envelope) {
        layer.style.inactiveAlpha = 1.f;
        layer.section = EnvelopeCurvePresentation::sourceSection(m_publication.snapshot.waveY().size(),
                m_publication.snapshot.zeroIndex());
        layer.segments = EnvelopeCurvePresentation::colours(
                { m_publication.loopStart, m_publication.sustain }, m_publication.end, m_publication.active);
    }
    auto publication = tags ? std::move(*tags) : m_source.curveGuideTags();
    publication.rawPointSize = m_settings.getGlobalSetting(AppSettings::PointSizeScale);
    const auto changes = m_source.installLayers({ std::move(layer) }, { m_publication.active, m_publication.drawScales },
            readMetadata(), std::move(publication));
    publishChanges(changes, round, true);
}

void EnvelopeCurveModel::publishChanges(const NumericCurveSource::Changes& changes, const Round& round, bool modelChanged) {
    m_changePending |= modelChanged;
    if (round) {
        m_notice = CompletionNotice { round, changes };
        return;
    }
    const QPointer<EnvelopeCurveModel> alive(this);
    m_source.notify(changes);
    if (alive && std::exchange(m_changePending, false)) {
        Q_EMIT changed();
    }
}

void EnvelopeCurveModel::reportUnavailable(const Round& round) {
    QString message;
    switch (m_publication.status) {
        case EnvelopeGraphicSource::Status::MissingMesh:
            message = tr("Cannot display the selected envelope: its authored mesh is unavailable.");
            break;
        case EnvelopeGraphicSource::Status::GuidesUnavailable:
            message = tr("Cannot display the selected envelope: a source or referenced guide curve is unavailable.");
            break;
        case EnvelopeGraphicSource::Status::InvalidGroup:
            message = tr("Cannot display the selected envelope: its restored group is invalid.");
            break;
        default:
            return;
    }
    const auto status = m_publication.status;
    const int group = m_publication.group;
    const int layer = m_publication.layer;
    // Also delivers initial failures after the host has connected its console.
    QMetaObject::invokeMethod(this, [this, message, status, group, layer, round] {
        // A pending retry has not replaced the current failed publication yet.
        if ((!round || (m_products && m_products->isCurrentRound(round)))
                && m_publication.status == status && m_publication.group == group && m_publication.layer == layer) {
            Q_EMIT errorOccurred(message);
        }
    }, Qt::QueuedConnection);
}

}
