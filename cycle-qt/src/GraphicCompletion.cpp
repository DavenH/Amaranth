#include <algorithm>
#include <utility>

#include <QPointer>

#include "GraphicCompletion.h"

namespace CycleQt {

struct GraphicCompletion::Slot {
    QPointer<QObject> owner;
    Callback prepare;
    Callback publish;
    Phase phase { Phase::Source };
    bool active { true };
};

struct GraphicCompletion::State {
    Round current;
    Round prepared;
    std::vector<std::weak_ptr<Slot>> slots;
    bool active { true };
};

GraphicCompletion::Subscription::Subscription(std::shared_ptr<Slot> slot) : m_slot(std::move(slot)) {
}

GraphicCompletion::Subscription::~Subscription() {
    m_slot->active = false;
}

GraphicCompletion::GraphicCompletion() : m_state(std::make_shared<State>()) {
}

GraphicCompletion::~GraphicCompletion() {
    retire();
}

std::unique_ptr<GraphicCompletion::Subscription> GraphicCompletion::subscribe(
        QObject& owner, Callback prepare, Callback publish, Phase phase) {
    const auto state = m_state;
    state->slots.erase(std::remove_if(state->slots.begin(), state->slots.end(),
            [](const auto& slot) { return slot.expired(); }), state->slots.end());
    auto slot = std::make_shared<Slot>();
    slot->owner = &owner;
    slot->prepare = std::move(prepare);
    slot->publish = std::move(publish);
    slot->phase = phase;
    slot->active = state->active;
    state->slots.push_back(slot);
    return std::unique_ptr<Subscription>(new Subscription(std::move(slot)));
}

GraphicCompletion::Delivery GraphicCompletion::prepare(CompletedGraphicRound facts) {
    const auto state = m_state;
    Delivery delivery;
    if (!state->active) {
        return delivery;
    }
    state->prepared.reset();
    delivery.m_round = std::make_shared<const CompletedGraphicRound>(std::move(facts));
    for (const auto& weak : state->slots) {
        if (auto slot = weak.lock(); slot && slot->active && slot->owner) {
            delivery.m_slots.push_back(std::move(slot));
        }
    }
    state->current = delivery.m_round;
    for (const auto phase : { Phase::Source, Phase::Decoration }) {
        for (const auto& slot : delivery.m_slots) {
            if (!state->active || state->current != delivery.m_round) {
                return delivery;
            }
            if (slot->active && slot->owner && slot->phase == phase) {
                slot->prepare(delivery.m_round);
                if (!state->active || state->current != delivery.m_round) {
                    return delivery;
                }
            }
        }
    }
    if (state->active && state->current == delivery.m_round) {
        state->prepared = delivery.m_round;
    }
    return delivery;
}

void GraphicCompletion::publish(const Delivery& delivery) {
    const auto state = m_state;
    for (const auto& slot : delivery.m_slots) {
        if (!state->active || state->current != delivery.m_round) {
            return;
        }
        if (slot->active && slot->owner) {
            slot->publish(delivery.m_round);
            if (!state->active || state->current != delivery.m_round) {
                return;
            }
        }
    }
}

bool GraphicCompletion::current(const Round& round) const {
    return m_state->active && round && m_state->current == round;
}

GraphicCompletion::Round GraphicCompletion::completed() const {
    return m_state->prepared;
}

void GraphicCompletion::invalidate() {
    m_state->current.reset();
    m_state->prepared.reset();
}

void GraphicCompletion::retire() {
    const auto state = m_state;
    state->active = false;
    state->current.reset();
    state->prepared.reset();
    for (const auto& weak : state->slots) {
        if (const auto slot = weak.lock()) {
            slot->active = false;
        }
    }
}

}
