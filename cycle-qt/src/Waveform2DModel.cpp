#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/WaveformPresentation.h>
#include <Util/CycleEnums.h>

#include "Waveform2DModel.h"
#include "GraphicProductsModel.h"
#include "domain/NumericWaveformSnapshot.h"

namespace CycleQt {
namespace {

bool positionChanged(const CycleMorphDocument::Snapshot& before, const CycleMorphDocument::Snapshot& after) {
    return before.primaryAxis != after.primaryAxis || before.values[0] != after.values[0]
            || before.values[1] != after.values[1] || before.values[2] != after.values[2];
}

}

bool Waveform2DModel::Identity::operator==(const Identity& other) const {
    return generation == other.generation && slot == other.slot && layer == other.layer;
}

Waveform2DModel::Waveform2DModel(CycleEngineBootstrap& engine, PresetSession& session,
                               GraphicProductsModel& products, QObject* parent) :
        QObject         (parent)
    ,   m_observedMorph (products.morph())
    ,   m_intents       (engine.morphDocument().snapshot())
    ,   m_graphics      (engine.repository())
    ,   m_tagCapture    (engine.repository())
    ,   m_source        (WaveformPresentation::curve(), this)
    ,   m_products      (&products)
    ,   m_library       (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_morph         (engine.morphDocument())
    ,   m_settings      (engine.repository().get<Settings>("Settings")) {
    setObjectName(QStringLiteral("waveform2DModel"));
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); });
    connect(&products, &GraphicProductsModel::preparationSettled, this, [this] {
        if (isSettled()) {
            Q_EMIT preparationSettled();
        }
    });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_receipt.reset();
        m_products = nullptr;
        queueRefresh(Pull);
    });
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    queueRefresh(Curve);
}

Waveform2DModel::~Waveform2DModel() {
    m_completionSubscription.reset();
}

bool Waveform2DModel::isSettled() const {
    return m_products && m_products->isSettled() && (m_pending & ~Tags) == 0
            && m_preparationRequests != 0;
}

void Waveform2DModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_intents.restored(m_morph.snapshot());
        queueRefresh(Curve);
        return;
    }
    const bool morph = (changes & PresetSession::MorphChanged) != 0;
    if (morph) {
        m_intents.morphChanged(m_morph.snapshot());
    }
    if ((changes & PresetSession::GeometryChanged) != 0
            || ((changes & PresetSession::TimeCurveInvalidated) != 0 && !morph)) {
        m_intents.sourceChanged();
        queueRefresh(Curve);
    }
    if ((changes & PresetSession::EnvelopeGraphicChanged) != 0
            && m_graphics.envelopeAffectsCrossSection(m_settings.getGlobalSetting(AppSettings::CurrentEnvGroup))) {
        m_intents.sourceChanged();
        queueRefresh(Curve);
    }
    if ((changes & (PresetSession::MorphChanged | PresetSession::StateChanged
            | PresetSession::TimeLayerActiveChanged)) != 0) {
        queueRefresh(Pull);
    }
}

void Waveform2DModel::vertexDisplayChanged() {
    m_publication.drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    auto tags = m_source.curveGuideTags();
    tags.rawPointSize = m_settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    m_source.publishState({ m_source.state().active, m_publication.drawScales }, std::move(tags));
}

void Waveform2DModel::processingStageChanged() {
    const auto target = m_library.currentLayerTarget(LayerGroups::GroupTime);
    m_intents.processingStageChanged({ target, m_library.getEffectiveMesh(target.group),
            m_products ? m_products->authoredInputPreparationRevision() : 0 });
    queueRefresh(Curve);
}

void Waveform2DModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    const auto& target = change.target;
    if (target.group != LayerGroups::GroupTime || !m_library.isCurrentLayerTarget(target)) {
        return;
    }
    if (change.selectedBindingChanged) {
        m_intents.layerSelected();
        queueRefresh(Curve);
    } else if (change.bindingPrepared) {
        queueRefresh(Prepared);
    } else if (change.graphics != PresetSession::SourceLayerRefresh::Graphics::None) {
        queueRefresh(Tags);
    }
}

Waveform2DModel::Identity Waveform2DModel::selectedIdentity() const {
    const auto& group = m_library.getLayerGroup(LayerGroups::GroupTime);
    const int layer = group.current;
    return juce::isPositiveAndBelow(layer, group.size())
            ? Identity { m_library.getLoadGeneration(), group.layers[std::size_t(layer)].mutationStamp, layer }
            : Identity { m_library.getLoadGeneration(), 0, -1 };
}

void Waveform2DModel::layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) {
    if (cause == MeshLibrary::ChangeCause::ScratchRoute) {
        if (sourceGroup == LayerGroups::GroupTime) {
            m_intents.sourceChanged();
            queueRefresh(Curve);
        }
        return;
    }
    if (group == LayerGroups::GroupTime) {
        const auto identity = selectedIdentity();
        if (cause == MeshLibrary::ChangeCause::Selection || cause == MeshLibrary::ChangeCause::Reorder) {
            m_intents.layerSelected();
        } else if (index < 0 || index == identity.layer || !(identity == m_identity)) {
            m_intents.sourceChanged();
        }
        if (index < 0 || index == identity.layer || !(identity == m_identity)) {
            queueRefresh(Curve);
        }
    } else {
        dependencyChanged(group);
    }
}

void Waveform2DModel::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause cause) {
    if (group == LayerGroups::GroupTime) {
        // Selection's first notification owns its seed intent. The effective
        // mesh pass must not overwrite a later reentrant primary movement.
        if (cause == MeshLibrary::ChangeCause::Preview || cause == MeshLibrary::ChangeCause::Replacement
                || cause == MeshLibrary::ChangeCause::LocalContent) {
            m_intents.effectiveBindingChanged();
        } else if (cause != MeshLibrary::ChangeCause::Selection) {
            m_intents.sourceChanged();
        }
        queueRefresh(Curve);
    } else {
        dependencyChanged(group);
    }
}

void Waveform2DModel::layerAdded(int group, int, MeshLibrary::ChangeCause cause) {
    membershipChanged(group, cause);
}

void Waveform2DModel::layerRemoved(int group, int, MeshLibrary::ChangeCause cause) {
    if (group == LayerGroups::GroupGuideCurve) {
        queueRefresh(Tags);
    }
    membershipChanged(group, cause);
}

void Waveform2DModel::membershipChanged(int group, MeshLibrary::ChangeCause cause) {
    if (group == LayerGroups::GroupTime) {
        if (cause == MeshLibrary::ChangeCause::Selection) {
            m_intents.layerSelected();
        } else if (!(selectedIdentity() == m_identity)) {
            m_intents.sourceChanged();
        }
        if (cause == MeshLibrary::ChangeCause::Selection || !(selectedIdentity() == m_identity)) {
            queueRefresh(Curve);
        }
    } else {
        dependencyChanged(group);
    }
}

void Waveform2DModel::dependencyChanged(int group) {
    if (m_graphics.envelopeAffectsCrossSection(group)
            || (group == LayerGroups::GroupGuideCurve && m_graphics.guideAffectsCrossSection())) {
        m_intents.sourceChanged();
        queueRefresh(Curve);
    }
}

void Waveform2DModel::queueRefresh(unsigned requests) {
    m_pending |= requests;
    if ((requests & ~Tags) != 0) {
        const QPointer<Waveform2DModel> alive(this);
        Q_EMIT preparationInvalidated();
        if (!alive) {
            return;
        }
    }
    if (m_products && (m_pending & ~Tags) != 0 && !localRound()) {
        m_products->requestAuthoredRefresh();
        return;
    }
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refreshLocal();
    }, Qt::QueuedConnection);
}

Waveform2DModel::Round Waveform2DModel::localRound() const {
    if (!m_products || !m_products->isSettled() || (m_pending & ~(Pull | Tags)) != 0) {
        return {};
    }
    auto round = m_products->completedPublication();
    if (!round || !m_products->isCurrentRound(round) || !(selectedIdentity() == m_identity)
            || positionChanged(m_observedMorph, m_morph.snapshot())
            || positionChanged(m_observedMorph, round->morph)
            || round->authoredInputRevision != m_products->authoredInputPreparationRevision()) {
        return {};
    }
    // Seed-bearing source callbacks always queue Curve. A pure settled Pull
    // only updates display metadata over this completed, unchanged raw binding.
    return round;
}

void Waveform2DModel::refreshLocal() {
    if (!m_products) {
        m_pending = 0;
        clearProvider();
        return;
    }
    if (m_pending == 0) {
        return;
    }
    const auto round = localRound();
    if (!round) {
        m_products->requestAuthoredRefresh();
        return;
    }
    const auto requests = std::exchange(m_pending, 0u);
    const auto intent = m_intents.take();
    const QPointer<Waveform2DModel> alive(this);
    if (!refresh(requests, intent, round)) {
        return;
    }
    publishCompleted(round);
    if (alive && m_products && m_products->isCurrentRound(round) && isSettled()) {
        Q_EMIT preparationSettled();
    }
}

void Waveform2DModel::clearProvider() {
    m_publication = {};
    m_hasDisplayPublication = false;
    m_waveform.reset();
    m_error.clear();
    m_changedPending = false;
    m_tagCapture.clear();
    const auto changes = install(true, { nullptr, m_settings.getGlobalSettingValue(AppSettings::PointSizeScale) });
    const QPointer<Waveform2DModel> alive(this);
    m_source.notify(changes);
    if (alive) {
        Q_EMIT changed();
    }
}

void Waveform2DModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    if (round->playbackPosition) {
        m_intents.playbackPositionPublished();
        m_pending |= Curve;
    }
    if (round->morphRefresh) {
        m_intents.sourceChanged();
        m_pending |= Curve;
    }
    const auto requests = std::exchange(m_pending, 0u) | Pull;
    const auto intent = m_intents.take();
    refresh(requests, intent, round);
}

void Waveform2DModel::publishCompleted(const Round& round) {
    if (!m_receipt || m_receipt->round != round || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    const auto receipt = std::exchange(m_receipt, std::nullopt);
    const QPointer<Waveform2DModel> alive(this);
    m_source.notify(receipt->source);
    if (!alive || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    if (receipt->changed) {
        m_changedPending = false;
        Q_EMIT changed();
    }
}

bool Waveform2DModel::refresh(unsigned requests, Intent intent, const Round& round) {
    const auto& morph = round->morph;
    const auto identity = selectedIdentity();
    const bool prepared = intent.seed != AuthoredSourceIntent::Seed::None
            || (requests & Curve) != 0 || !(identity == m_identity)
            || positionChanged(m_observedMorph, morph);
    if (prepared) {
        if (!prepareCurve(intent, static_cast<float>(morph.value(morph.primaryAxis)), round)) {
            return false;
        }
        m_identity = identity;
    }
    const bool captured = !prepared && (requests & Prepared) != 0;
    if (captured) {
        ++m_preparationRequests;
        m_publication = m_graphics.preparedCurrent();
        captureCurve();
    }
    m_observedMorph = morph;
    m_publication.active = m_graphics.isCurrentActive();
    m_publication.drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    auto tags = m_source.curveGuideTags();
    tags.rawPointSize = m_settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    const bool retainedStage = intent.projection == AuthoredSourceIntent::Projection::EstablishedState
            && m_publication.status != TimeGraphicSource::Status::Ready
            && m_publication.status != TimeGraphicSource::Status::Empty;
    if (!retainedStage && (prepared || captured || (requests & Tags) != 0)) {
        tags = captureTags();
    }
    const auto changes = install(prepared || captured, std::move(tags));
    m_changedPending |= prepared || captured || changes.numeric;
    m_receipt = Receipt { round, changes, m_changedPending };
    return true;
}

bool Waveform2DModel::prepareCurve(Intent intent, float progress, const Round& round) {
    ++m_preparationRequests;
    const QPointer<Waveform2DModel> alive(this);
    auto publication = m_publication;
    if (intent.projection == AuthoredSourceIntent::Projection::EstablishedState) {
        publication = m_graphics.preparedCurrent();
        if (intent.established && intent.established->completed(round->authoredInputRevision)) {
            auto prepared = m_graphics.prepareEstablishedState(intent.established->target, intent.established->expected);
            if (prepared.status == TimeGraphicSource::Status::Ready || prepared.status == TimeGraphicSource::Status::Empty) {
                publication = std::move(prepared);
            } else {
                publication.status = prepared.status;
            }
        } else {
            publication.status = round->status == GraphicProductsSource::Status::GuidesUnavailable
                    ? TimeGraphicSource::Status::GuidesUnavailable : TimeGraphicSource::Status::SourceUnavailable;
        }
        if (!alive || !m_products || !m_products->isCurrentRound(round)) {
            return false;
        }
        if (publication.status != TimeGraphicSource::Status::Ready && publication.status != TimeGraphicSource::Status::Empty) {
            publication.snapshot = m_publication.snapshot;
            m_publication = std::move(publication);
            updateError();
            return true;
        }
    } else if (intent.projection == AuthoredSourceIntent::Projection::EffectiveBinding) {
        publication = intent.seed == AuthoredSourceIntent::Seed::LayerSelection
                ? m_graphics.prepareLayerSelectionAndEffectiveBinding() : m_graphics.prepareEffectiveBinding();
    } else if (intent.seed == AuthoredSourceIntent::Seed::LayerSelection) {
        publication = intent.projection == AuthoredSourceIntent::Projection::CrossSection
                ? m_graphics.prepareLayerSelectionAndRefresh() : m_graphics.prepareLayerSelection();
    } else if (intent.projection == AuthoredSourceIntent::Projection::PrimaryPosition) {
        publication = m_graphics.preparePrimaryPositionWithEstablishedSeeds(progress);
    } else {
        publication = m_graphics.prepareCrossSection();
    }
    if (!alive || !m_products || !m_products->isCurrentRound(round)) {
        return false;
    }
    m_publication = std::move(publication);
    captureCurve();
    return true;
}

void Waveform2DModel::captureCurve() {
    m_hasDisplayPublication = m_publication.status == TimeGraphicSource::Status::Ready
            || m_publication.status == TimeGraphicSource::Status::Empty;
    m_waveform = numericWaveformSnapshot(m_publication.snapshot, m_publication.active, m_publication.drawScales);
    if (m_waveform != nullptr) {
        ++m_sourceCopies;
        m_copiedValues += m_waveform->points.size();
    }
    updateError();
}

CurveGuideTagPublication Waveform2DModel::captureTags() {
    CurveGuideTagPublication tags { nullptr, m_settings.getGlobalSettingValue(AppSettings::PointSizeScale) };
    if (m_publication.status != TimeGraphicSource::Status::Ready && m_publication.status != TimeGraphicSource::Status::Empty) {
        m_tagCapture.clear();
        return tags;
    }
    const auto target = m_library.currentLayerTarget(LayerGroups::GroupTime);
    if (target.generation != m_identity.generation || target.slot != m_identity.slot
            || target.layer != m_publication.layer) {
        m_tagCapture.clear();
        return tags;
    }
    tags.prepared = m_tagCapture.capture(m_publication.snapshot, target,
            [this, &target](const Mesh* mesh) { return m_graphics.isPreparedBinding(target, mesh); }, true);
    return tags;
}

NumericCurveSource::Changes Waveform2DModel::install(bool prepared, CurveGuideTagPublication tags) {
    const CurveState state { m_publication.active, m_publication.drawScales };
    if (prepared) {
        return m_source.install(m_waveform, state, std::move(tags));
    }
    return m_source.installState(state, std::move(tags));
}

void Waveform2DModel::updateError() {
    const auto previous = m_error;
    m_error.clear();
    using Status = TimeGraphicSource::Status;
    if (m_publication.status == Status::GuidesUnavailable) {
        m_error = tr("Cannot display the selected waveshape: a referenced guide is unavailable.");
    } else if (m_publication.status == Status::SourceUnavailable || m_publication.status == Status::MissingMesh) {
        m_error = tr("Cannot display the selected waveshape: its authored source is unavailable.");
    }
    if (!m_error.isEmpty() && m_error != previous) {
        const auto request = m_preparationRequests;
        const auto message = m_error;
        QMetaObject::invokeMethod(this, [this, message, request] {
            if (m_preparationRequests == request && m_error == message) {
                Q_EMIT errorOccurred(message);
            }
        }, Qt::QueuedConnection);
    }
}

}
