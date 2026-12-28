#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Util/CycleEnums.h>

#include "TimeDepthLineModel.h"
#include "GraphicProductsModel.h"
#include "Waveform2DModel.h"

namespace CycleQt {

TimeDepthLineModel::TimeDepthLineModel(CycleEngineBootstrap& engine, PresetSession& session,
                                     Waveform2DModel& raw, GraphicProductsModel& products, QObject* parent) :
        DepthLineSource (parent)
    ,   m_stage         (engine.repository().get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage))
    ,   m_depth         (engine.repository())
    ,   m_library       (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_settings      (engine.repository().get<Settings>("Settings"))
    ,   m_raw           (&raw)
    ,   m_products      (&products) {
    setObjectName(QStringLiteral("timeDepthLineModel"));
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
    connect(&raw, &Waveform2DModel::changed, this, &TimeDepthLineModel::producersSettled);
    connect(&raw, &Waveform2DModel::preparationSettled, this, &TimeDepthLineModel::producersSettled);
    connect(&products, &GraphicProductsModel::preparationSettled, this, &TimeDepthLineModel::producersSettled);
    connect(&raw, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_raw = nullptr;
        retire();
        notify();
    });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_products = nullptr;
        retire();
        notify();
    });
    m_subscription = session.subscribe(*this);
    updateState();
    queueRefresh(true);
}

TimeDepthLineModel::~TimeDepthLineModel() {
    m_completionSubscription.reset();
    m_subscription.reset();
    if (m_raw) {
        disconnect(m_raw, nullptr, this, nullptr);
    }
    if (m_products) {
        disconnect(m_products, nullptr, this, nullptr);
    }
}

bool TimeDepthLineModel::updateState() {
    const State next { m_raw && m_products && m_publication.lines != nullptr,
                       m_settings.getGlobalSettingValue(AppSettings::PointSizeScale), 1.f };
    const bool changed = m_state.visible != next.visible || m_state.pointSizeScale != next.pointSizeScale
            || m_state.interceptScale != next.interceptScale;
    m_state = next;
    return changed;
}

void TimeDepthLineModel::refreshPresentationMetadata() {
    m_notificationPending |= updateState();
    notify();
}

void TimeDepthLineModel::vertexDisplayChanged() { refreshPresentationMetadata(); }

void TimeDepthLineModel::retire() {
    m_notice.reset();
    m_pending = false;
    m_depth.retire();
    m_publication = {};
    m_rawRevision = 0;
    m_scratchRevision = 0;
    ++m_revision;
    updateState();
    m_notificationPending = true;
}

void TimeDepthLineModel::sessionChanged(unsigned changes) {
    const bool document = (changes & PresetSession::DocumentChanged) != 0;
    if (document) {
        retire();
    }
    bool rebuild = (changes & (PresetSession::DocumentChanged | PresetSession::GeometryChanged
                              | PresetSession::TimeCurveInvalidated)) != 0;
    const int stage = m_settings.getGlobalSettingValue(AppSettings::ViewStage);
    rebuild |= std::exchange(m_stage, stage) != stage;
    if ((changes & (PresetSession::EnvelopeGraphicChanged | PresetSession::EnvelopeActivationChanged)) != 0) {
        rebuild |= m_depth.envelopeAffectsDepth(m_settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup));
    }
    if ((changes & PresetSession::EnvelopeGraphicGlobalChanged) != 0) {
        rebuild |= m_depth.hasScratchDependency();
    }
    queueRefresh(rebuild);
    m_notificationPending |= updateState() || document;
    notify();
}

void TimeDepthLineModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    const auto& target = change.target;
    if (target.generation != m_library.getLoadGeneration()) {
        return;
    }
    if (target.group == LayerGroups::GroupGuideCurve) {
        const bool global = change.graphics == PresetSession::SourceLayerRefresh::Graphics::Global;
        const bool affected = global ? m_depth.guideAffectsDepth(-1) || m_depth.hasScratchDependency()
                : m_depth.guideAffectsDepth(target.layer);
        const bool published = change.bindingPrepared
                || change.graphics != PresetSession::SourceLayerRefresh::Graphics::None;
        if (published && (global || m_library.isLayerTarget(target))) {
            queueRefresh(affected);
        }
    }
}

void TimeDepthLineModel::producersSettled() {
    if (!m_raw || !m_products) {
        return;
    }
    const bool rawChanged = m_raw->preparationRevision() != m_rawRevision;
    const bool scratchChanged = m_depth.hasScratchDependency()
            && m_products->scratchPreparationRevision() != m_scratchRevision;
    queueRefresh(rawChanged || scratchChanged);
}

void TimeDepthLineModel::queueRefresh(bool rebuild) {
    m_pending |= rebuild;
    if (!m_pending || m_refreshQueued || !m_raw || !m_products) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refresh();
    }, Qt::QueuedConnection);
}

void TimeDepthLineModel::refresh() {
    if (!m_pending || !m_raw || !m_products || !m_raw->isSettled() || !m_products->isSettled()) {
        return;
    }
    prepare(m_products->scratchPreparationRevision());
    notify();
}

void TimeDepthLineModel::prepareCompleted(const Round& round) {
    if (!m_raw || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_notice = round;
    const auto scratch = round->envelopeRevisions[LayerGroups::GroupScratch];
    m_pending |= m_raw->preparationRevision() != m_rawRevision
            || (m_depth.hasScratchDependency() && scratch != m_scratchRevision);
    if (m_pending) {
        prepare(scratch);
    }
}

void TimeDepthLineModel::prepare(qulonglong scratchRevision) {
    m_pending = false;
    m_rawRevision = m_raw->preparationRevision();
    m_scratchRevision = scratchRevision;
    m_publication = m_depth.prepare(m_raw->publication());
    ++m_revision;
    updateState();
    m_notificationPending = true;
}

void TimeDepthLineModel::publishCompleted(const Round& round) {
    if (m_notice == round && m_products && m_products->isCurrentRound(round)) {
        m_notice.reset();
        notify();
    }
}

void TimeDepthLineModel::notify() {
    if (std::exchange(m_notificationPending, false)) {
        Q_EMIT changed();
    }
}

}
