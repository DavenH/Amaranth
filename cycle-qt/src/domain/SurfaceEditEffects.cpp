#include <utility>

#include <App/Settings.h>
#include <Inter/MeshInteractionRefresh.h>
#include <Inter/PointListInteraction.h>
#include <Util/CycleEnums.h>

#include "SurfaceEditEffects.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

struct SurfaceEditEffects::Lifetime {
    SurfaceEditEffects* owner {};
    std::uint64_t serial {};
    bool flushing {};
};

SurfaceEditEffects::Event::Event(SurfaceEditEffects& owner) :
        lifetime  (owner.m_lifetime)
    ,   serial    (lifetime->serial)
    ,   source    (owner.m_source)
    ,   operation (owner.m_history.operation()) {
}

bool SurfaceEditEffects::Event::alive() const {
    return lifetime->owner != nullptr && lifetime->serial == serial && operation.valid();
}

bool SurfaceEditEffects::Event::sameSource() const {
    // A successor event may retire this continuation while the captured source
    // epoch still owns accepted canonical work from its predecessor.
    return lifetime->owner != nullptr && operation.valid() && source.current && source.current();
}

bool SurfaceEditEffects::Event::valid() const { return alive() && sameSource(); }

bool SurfaceEditEffects::Event::run(const std::function<bool()>& callback) const {
    return valid() && (!callback || callback()) && valid();
}

SurfaceEditEffects::SurfaceEditEffects(SessionHistory& history, Settings& settings) :
        m_history  (history)
    ,   m_settings (settings)
    ,   m_lifetime (std::make_shared<Lifetime>()) {
    m_lifetime->owner = this;
}

SurfaceEditEffects::~SurfaceEditEffects() {
    m_lifetime->owner = nullptr;
    abandonQuiet();
}

bool SurfaceEditEffects::realtime() const {
    return m_settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
}

SurfaceEditEffects::Event SurfaceEditEffects::beginEvent() {
    ++m_lifetime->serial;
    return Event(*this);
}

bool SurfaceEditEffects::capture(Source source) {
    const auto previous = beginEvent();
    if (m_reduced && m_source.detail) {
        m_retiredDetail = m_source.detail;
        m_reduced = false;
    }
    flushPending();
    if (!previous.alive()) {
        return false;
    }
    m_source = std::move(source);
    m_changed = false;
    m_lowered = false;
    return m_source.current && m_source.current();
}

void SurfaceEditEffects::retainChange() { m_changed = true; }

bool SurfaceEditEffects::publish(bool prepared, bool canonical, const Event& event) {
    if (!event.valid()) {
        return false;
    }
    if (event.source.publish) {
        event.source.publish(prepared, canonical);
    }
    return event.valid();
}

bool SurfaceEditEffects::prepareSource(const Event& event, bool prepareRaw) {
    if ((prepareRaw && !event.run(event.source.raw)) || !event.run(event.source.local)) {
        return false;
    }
    return publish(true, true, event);
}

bool SurfaceEditEffects::prepareCaptured(const ReleaseState& state, const Event& event) {
    if (!event.valid()) {
        return false;
    }
    m_changed = state.changed;
    m_lowered = state.loweredDetail;
    return prepareSource(event, true);
}

bool SurfaceEditEffects::refresh(const Event& event) {
    MeshInteractionRefresh::Hooks hooks;
    hooks.prepareRaw = [&] { return event.run(event.source.raw); };
    hooks.updateLocal = [&] { return event.run(event.source.local); };
    hooks.updateOpposite = [&] { return event.run(event.source.opposite); };
    hooks.warrantsGlobalUpdate = event.source.active;
    hooks.isCurrentActive = event.source.active;
    hooks.realtime = [this] { return realtime(); };
    hooks.extraUpdateCondition = [] { return true; };
    hooks.queueUpdate = [&] {
        if (!event.valid()) {
            return false;
        }
        m_intent.refresh();
        return true;
    };
    hooks.repaint = [&] { return event.valid(); };
    bool simpleRepaint = false;
    return MeshInteractionRefresh::refresh({ m_changed, m_lowered, simpleRepaint }, hooks);
}

bool SurfaceEditEffects::refreshMovement(const Movement& movement, const Event& event) {
    if (!movement.valid || !event.valid()) {
        return false;
    }
    const bool previous = m_changed;
    m_changed = movement.prepareLocal;
    m_lowered = movement.loweredDetail;
    const bool active = event.source.active && event.source.active();
    const auto effects = PointListInteraction::effects(PointListInteraction::Phase::Movement,
            { m_changed, movement.firstMove, m_lowered, realtime(), active, true, false });
    if (effects.reduceDetail) {
        m_intent.reduce();
    }
    if (!refresh(event) || !event.valid()) {
        return false;
    }
    m_changed |= previous;
    return publish(movement.prepareLocal, false, event);
}

SurfaceEditEffects::Completion SurfaceEditEffects::captureCompletion(Completion completion) const {
    completion.releaseState = ReleaseState { m_changed, m_lowered };
    return completion;
}

bool SurfaceEditEffects::resumeRetiredCompletion(const Completion& completion, Source source) {
    if (!completion.accepted || !completion.releaseState || !capture(std::move(source))) {
        return false;
    }
    const auto event = beginEvent();
    // Capture restored applied detail; quiet retirement discarded unapplied intent.
    return finish(completion, event, {}, true);
}

bool SurfaceEditEffects::finish(const Completion& completion, const Event& event,
                               const std::function<bool()>& physicalUp) {
    return finish(completion, event, physicalUp, false);
}

bool SurfaceEditEffects::finish(const Completion& completion, const Event& event,
                               const std::function<bool()>& physicalUp, bool detailAlreadyRestored) {
    if (!completion.accepted || !event.valid()) {
        return false;
    }
    if (completion.releaseState) {
        m_changed = completion.releaseState->changed;
        m_lowered = completion.releaseState->loweredDetail;
    }
    if (!event.run(physicalUp)) {
        return false;
    }
    if (!completion.refreshRequested) {
        return true;
    }
    const bool active = event.source.active && event.source.active();
    const auto effects = PointListInteraction::effects(PointListInteraction::Phase::Release,
            { m_changed, false, m_lowered, realtime(), active, true, false });
    if (effects.restoreDetail && !detailAlreadyRestored) {
        m_intent.restore();
    }
    const bool prepared = m_changed;
    if (!refresh(event) || !event.valid()) {
        return false;
    }
    if (completion.recorded) {
        m_intent.refresh();
    }
    m_lowered = false;
    return publish(prepared, false, event);
}

void SurfaceEditEffects::flushPending() {
    if (m_lifetime->flushing) {
        return;
    }
    const Event event(*this);
    event.lifetime->flushing = true;
    struct FlushScope {
        std::shared_ptr<Lifetime> lifetime;
        ~FlushScope() { lifetime->flushing = false; }
    } scope { event.lifetime };
    const auto cleanup = std::exchange(m_retiredDetail, {});
    if (cleanup) {
        cleanup(false);
        if (!event.alive()) {
            return;
        }
    }
    if (!event.valid()) {
        m_intent.clear();
        return;
    }
    const auto pending = m_intent.take();
    if (pending.detail != 0 && event.source.detail) {
        m_reduced = pending.detail < 0;
        event.source.detail(m_reduced);
        if (!event.valid()) {
            if (pending.refresh && event.sameSource()) {
                event.lifetime->owner->m_intent.refresh();
            }
            return;
        }
    }
    if (pending.refresh) {
        publish(false, true, event);
    }
}

void SurfaceEditEffects::abandonQuiet() {
    ++m_lifetime->serial;
    if (m_reduced && m_source.detail) {
        m_retiredDetail = m_source.detail;
    }
    m_reduced = false;
    m_changed = false;
    m_lowered = false;
    m_intent.clear();
    m_source = {};
}

bool SurfaceEditEffects::prepareReplay(std::optional<VertexCoordinateEdits::Target> replayed, Source source,
        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared) {
    if (!replayed || !replayed->binding || !replayed->resolve || replayed->resolve() == nullptr) {
        return false;
    }
    return prepareTargetReplay(*replayed->binding, std::move(source), unprepared);
}

bool SurfaceEditEffects::prepareTargetReplay(const MeshLibrary::LayerTarget& target, Source source,
        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared) {
    return completeTarget(target, std::move(source), unprepared, true);
}

bool SurfaceEditEffects::adoptPreparedTarget(const MeshLibrary::LayerTarget& target, Source source,
        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared) {
    return completeTarget(target, std::move(source), unprepared, false);
}

bool SurfaceEditEffects::completeTarget(const MeshLibrary::LayerTarget& target, Source source,
        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared, bool prepareRaw) {
    if (!source.target || !sameTarget(target, *source.target)
            || !source.current || !source.current()) {
        // Completion retains durable storage scope without selecting its old layer.
        if (unprepared) {
            unprepared(target);
        }
        return true;
    }
    const auto previous = beginEvent();
    flushPending();
    if (!previous.alive()) {
        return false;
    }
    m_source = std::move(source);
    const Event event(*this);
    return prepareSource(event, prepareRaw);
}

}
