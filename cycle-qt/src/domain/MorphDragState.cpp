#include <utility>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Vertex.h>
#include <UI/Presentation/MorphSliderUpdatePolicy.h>
#include <Util/CycleEnums.h>

#include "MorphDragState.h"

namespace CycleQt {

struct MorphDragState::Lifetime {
    MorphDragState* owner {};
};

MorphDragState::MorphDragState(CycleEngineBootstrap& engine, std::function<void()> changed) :
        m_engine   (engine)
    ,   m_changed  (std::move(changed))
    ,   m_lifetime (std::make_shared<Lifetime>()) {
    m_lifetime->owner = this;
}

MorphDragState::~MorphDragState() {
    m_lifetime->owner = nullptr;
}

MorphDragState::Facts MorphDragState::facts() const {
    auto& repo = m_engine.repository();
    return { repo.get<MeshLibrary>("MeshLibrary").getLoadGeneration(),
             m_engine.morphDocument().snapshot().primaryAxis,
             repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawWave) != 0 };
}

bool MorphDragState::matches(Token token) const {
    return token != 0 && m_lease && m_lease->token == token;
}

bool MorphDragState::factsCurrent() const {
    if (!m_lease) {
        return false;
    }
    const auto current = facts();
    const auto& captured = m_lease->facts;
    return current.loadGeneration == captured.loadGeneration && current.primaryAxis == captured.primaryAxis
            && current.sampleMode == captured.sampleMode;
}

bool MorphDragState::tokenCurrent(Token token) const {
    return matches(token) && factsCurrent();
}

std::optional<int> MorphDragState::dimension(Token token) const {
    return tokenCurrent(token) ? std::optional<int>(m_lease->dimension) : std::nullopt;
}

MorphDragState::Token MorphDragState::checkedToken(const std::shared_ptr<Lifetime>& lifetime, Token token) {
    auto* owner = lifetime->owner;
    if (owner != nullptr && owner->tokenCurrent(token)) {
        return token;
    }
    if (owner != nullptr && owner->matches(token)) {
        owner->reconcile();
    }
    return 0;
}

MorphDragState::Token MorphDragState::begin(int dimension, const std::function<void(Token)>& accepted) {
    const bool pan = dimension == CycleMorphDocument::panDimension;
    if (m_lease || (!pan && dimension != Vertex::Time && dimension != Vertex::Red && dimension != Vertex::Blue)) {
        return 0;
    }
    const auto captured = facts();
    const Token token = ++m_nextToken;
    const bool eligible = MorphSliderUpdatePolicy::requestsDetailChange(
            captured.sampleMode, pan, dimension == captured.primaryAxis);
    m_lease = Lease { token, dimension, captured, eligible };
    if (eligible) {
        m_intent.reduce();
    }
    const auto lifetime = m_lifetime;
    const auto notify = m_changed;
    if (accepted) {
        accepted(token);
    }
    if (checkedToken(lifetime, token) == 0) {
        return 0;
    }
    if (notify) {
        notify();
    }
    return checkedToken(lifetime, token);
}

void MorphDragState::complete() {
    const auto completed = std::exchange(m_lease, std::nullopt);
    if (!completed) {
        return;
    }
    if (completed->detailEligible) {
        m_intent.restore();
    }
    const auto notify = m_changed;
    if (notify) {
        notify();
    }
}

bool MorphDragState::finish(Token token) {
    if (!matches(token)) {
        return false;
    }
    if (!factsCurrent()) {
        reconcile();
        return false;
    }
    complete();
    return true;
}

void MorphDragState::reconcile() {
    if (!m_lease || factsCurrent()) {
        return;
    }
    if (facts().loadGeneration != m_lease->facts.loadGeneration) {
        retire();
    } else {
        complete();
    }
}

void MorphDragState::retire(const std::function<void()>& beforeNotify) {
    const bool active = m_lease.has_value();
    m_lease.reset();
    m_intent.clear();
    const auto lifetime = m_lifetime;
    const auto notify = m_changed;
    if (beforeNotify) {
        beforeNotify();
    }
    if (active && lifetime->owner != nullptr && notify) {
        notify();
    }
}

AsyncUIUpdateIntent::Pending MorphDragState::take() { return m_intent.take(); }

}
