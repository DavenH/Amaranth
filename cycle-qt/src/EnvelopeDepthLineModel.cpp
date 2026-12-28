#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/EnvelopeCurvePresentation.h>
#include <Util/CycleEnums.h>

#include "EnvelopeDepthLineModel.h"
#include "EnvelopeCurveModel.h"
#include "GraphicProductsModel.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& first, const MeshLibrary::LayerTarget& second) {
    return first.generation == second.generation && first.slot == second.slot
            && first.group == second.group && first.layer == second.layer;
}

}

EnvelopeDepthLineModel::EnvelopeDepthLineModel(SingletonRepo& repo, PresetSession& session, EnvelopeCurveModel& curve,
                                             QObject* parent) :
        DepthLineSource (parent)
    ,   m_settings      (repo.get<Settings>("Settings"))
    ,   m_curve         (&curve)
    ,   m_products      (curve.products()) {
    setObjectName(QStringLiteral("envelopeDepthLineModel"));
    m_subscription = session.subscribe(*this);
    connect(&curve, &EnvelopeCurveModel::preparationInvalidated, this, &EnvelopeDepthLineModel::invalidate);
    connect(&curve, &EnvelopeCurveModel::preparationSettled, this, [this] { refresh(); });
    connect(&curve, &EnvelopeCurveModel::changed, this, [this] { refresh(); });
    connect(&curve, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_curve = nullptr;
        clear();
    });
    if (m_products) {
        m_completionSubscription = m_products->subscribeAuthored(*this,
                [this](const Round& round) { prepareCompleted(round); },
                [this](const Round& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
        connect(m_products, &QObject::destroyed, this, [this] {
            m_completionSubscription.reset();
            m_notice.reset();
            m_products = nullptr;
            refresh();
        });
    }
    refresh();
}

EnvelopeDepthLineModel::~EnvelopeDepthLineModel() {
    m_completionSubscription.reset();
}

bool EnvelopeDepthLineModel::currentPublication() const {
    if (!m_curve) {
        return false;
    }
    const auto& publication = m_curve->publication();
    return publication.status == EnvelopeGraphicSource::Status::Ready
            || publication.status == EnvelopeGraphicSource::Status::Empty;
}

bool EnvelopeDepthLineModel::updateState() {
    const bool visible = m_prepared != nullptr && m_snapshot && m_curve && m_curve->retainedDisplayCurrent()
            && sameTarget(m_target, m_curve->publication().target)
            && &m_snapshot->colorPoints() == &m_curve->publication().snapshot.colorPoints();
    const State next { visible,
                       m_settings.getGlobalSettingValue(AppSettings::PointSizeScale), 1.f };
    const bool changed = m_state.visible != next.visible || m_state.pointSizeScale != next.pointSizeScale;
    m_state = next;
    return changed;
}

void EnvelopeDepthLineModel::refresh(const Round& round) {
    if (!m_curve || (round ? !m_products || !m_products->isCurrentRound(round) : !m_curve->isSettled())) {
        return;
    }
    if (!currentPublication()) {
        clear(round);
        return;
    }
    const auto& publication = m_curve->publication();
    if (m_snapshot && sameTarget(m_target, publication.target)
            && &m_snapshot->colorPoints() == &publication.snapshot.colorPoints()) {
        m_notificationPending |= updateState();
        notify(round);
        return;
    }
    m_snapshot = publication.snapshot;
    m_target = publication.target;
    const auto paths = EnvelopeCurvePresentation::pathStyle();
    LinePathPreparation::Context context;
    context.guideApplicable = paths.guidePathsApplicable;
    context.speedApplicable = paths.speedPathsApplicable;
    m_prepared = std::make_shared<const DepthLinePresentation::Prepared>(
            m_builder.prepare(m_snapshot->colorPoints(), context, {}, false));
    ++m_revision;
    updateState();
    m_notificationPending = true;
    notify(round);
}

void EnvelopeDepthLineModel::prepareCompleted(const Round& round) {
    if (m_products && m_products->isCurrentRound(round)) {
        m_notice = round;
        refresh(round);
    }
}

void EnvelopeDepthLineModel::publishCompleted(const Round& round) {
    if (m_notice == round && m_products && m_products->isCurrentRound(round)) {
        m_notice.reset();
        notify();
    }
}

void EnvelopeDepthLineModel::invalidate() {
    refreshPresentationMetadata();
}

void EnvelopeDepthLineModel::clear(const Round& round) {
    if (!round) {
        m_notice.reset();
    }
    const bool hadProduct = m_prepared != nullptr;
    m_prepared.reset();
    m_snapshot.reset();
    m_target = {};
    if (hadProduct) {
        ++m_revision;
    }
    m_notificationPending |= updateState() || hadProduct;
    notify(round);
}

void EnvelopeDepthLineModel::refreshPresentationMetadata() {
    m_notificationPending |= updateState();
    notify();
}

void EnvelopeDepthLineModel::notify(const Round& round) {
    if (round) {
        m_notice = round;
    } else if (std::exchange(m_notificationPending, false)) {
        Q_EMIT changed();
    }
}

void EnvelopeDepthLineModel::vertexDisplayChanged() { refreshPresentationMetadata(); }

void EnvelopeDepthLineModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        clear();
        return;
    }
    refreshPresentationMetadata();
}

}
