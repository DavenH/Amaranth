#include <algorithm>
#include <cmath>
#include <utility>

#include <UI/Presentation/UndoHistoryPresentation.h>

#include "ParameterEdits.h"

namespace CycleQt {

class ParameterEdits::Operation final {
public:
    explicit Operation(ParameterEdits& owner) :
            history    (owner.history.operation())
        ,   lifetime   (owner.lifetime)
        ,   generation (lifetime->generation)
        ,   publish    (owner.publish) {
    }

    bool valid() const {
        return history.valid() && lifetime->alive && lifetime->generation == generation;
    }

    void advance() {
        generation = ++lifetime->generation;
    }

    std::optional<double> read(const Binding& binding) const {
        const auto reader = binding.read;
        if (!valid() || !reader) {
            return {};
        }
        ++lifetime->counts.reads;
        const auto value = reader();
        return valid() ? value : std::nullopt;
    }

    bool canContinue(const Binding& binding) const {
        const auto admission = binding.canContinue;
        if (!valid()) {
            return false;
        }
        const bool accepted = !admission || admission();
        return accepted && valid();
    }

    bool assign(const Binding& binding, double value) {
        // Both callable and bookkeeping must survive a synchronous owner listener
        // cancelling, loading another preset, or destroying the borrowing session.
        const auto setter = binding.assign;
        if (!valid() || !setter) {
            return false;
        }
        const auto change = setter(value);
        if (change.accepted && change.targetChanged) {
            ++lifetime->counts.writes;
        }
        return change.accepted && valid();
    }

    void notify() const {
        if (valid() && !history.retiring() && publish) {
            publish();
        }
    }

private:
    SessionHistory::Operation history;
    std::shared_ptr<Lifetime> lifetime;
    std::uint64_t generation;
    std::function<void()> publish;
};

class ParameterEdits::Action final : public SessionHistory::Action {
public:
    Action(ParameterEdits& owner, Delta delta) :
            owner (owner)
        ,   delta (std::move(delta)) {
    }

    bool isApplied() const override {
        Operation operation(owner);
        return operation.read(delta.binding) == delta.after;
    }

    bool perform() override {
        return replay(delta.after);
    }

    bool undo() override {
        return replay(delta.before);
    }

private:
    bool replay(double value) {
        Operation operation(owner);
        // Original SliderValueChangedAction replay is an absolute assignment,
        // including after an intentionally untracked middle-button reset.
        const bool assigned = operation.assign(delta.binding, value);
        if (assigned) {
            operation.notify();
        }
        return assigned && operation.valid();
    }

    ParameterEdits& owner;
    const Delta delta;
};

ParameterEdits::ParameterEdits(SessionHistory& history, Model model, std::function<void()> publish) :
        history (history)
    ,   model   (std::move(model))
    ,   publish (std::move(publish)) {
}

ParameterEdits::~ParameterEdits() {
    history.clear();
    lifetime->alive = false;
    ++lifetime->generation;
}

std::optional<ParameterEdits::Binding> ParameterEdits::bind(int index) const {
    if (const auto binder = model.bind) {
        return binder(index);
    }
    const auto getter = model.get;
    const auto setter = model.set;
    if (!getter || !setter) {
        return {};
    }
    return Binding {
        [getter, index] { return std::optional<double>(getter(index)); },
        [setter, index](double value) { return setter(index, value); },
        {}
    };
}

bool ParameterEdits::start(int index, Operation& operation) {
    if (history.active() || index < 0 || index >= model.count) {
        return false;
    }

    const bool readAcceptedValue = bool(model.bind);
    const auto binding = bind(index);
    if (!operation.valid() || !binding || !binding->read || !binding->assign
            || !operation.canContinue(*binding)) {
        return false;
    }
    const auto value = operation.read(*binding);
    if (!operation.valid() || !value || !std::isfinite(*value) || !history.begin(*this)) {
        return false;
    }

    gesture = Delta { *binding, *value, *value, readAcceptedValue };
    operation.advance();
    return true;
}

bool ParameterEdits::canContinue(Operation& operation) {
    const auto binding = gesture->binding;
    if (operation.canContinue(binding)) {
        return true;
    }
    if (operation.valid() && restore(operation)) {
        operation.notify();
    }
    return false;
}

bool ParameterEdits::move(double value, Operation& operation) {
    if (!active() || !std::isfinite(value) || !canContinue(operation)) {
        return false;
    }

    value = std::clamp(value, 0.0, 1.0);
    const auto previous = *gesture;
    if (value == previous.after || operation.read(previous.binding) != previous.after) {
        return false;
    }

    // The owner publishes synchronously after writing. A reentrant cancel must
    // already know the new scalar, and an interrupted movement must not restore it.
    gesture->after = value;
    operation.advance();
    const bool assigned = operation.assign(previous.binding, value);
    if (!operation.valid()) {
        return false;
    }
    if (!assigned) {
        gesture->after = previous.after;
        return false;
    }
    return acceptValue(previous, operation);
}

bool ParameterEdits::acceptValue(const Delta& previous, Operation& operation) {
    if (!previous.readAcceptedValue) {
        return true;
    }
    const auto accepted = operation.read(previous.binding);
    if (!operation.valid()) {
        return false;
    }
    if (!accepted || !std::isfinite(*accepted)) {
        if (restore(operation)) {
            operation.notify();
        }
        return false;
    }
    gesture->after = *accepted;
    return true;
}

bool ParameterEdits::finish(Operation& operation) {
    if (!active() || !canContinue(operation)) {
        return false;
    }

    std::unique_ptr<SessionHistory::Action> action;
    if (changed()) {
        action = std::make_unique<Action>(*this, *gesture);
    }

    if (!history.commit(*this, std::move(action), UndoHistoryPresentation::sliderAdjustment)
            || !operation.valid()) {
        return false;
    }
    gesture.reset();
    operation.advance();
    return true;
}

bool ParameterEdits::restore(Operation& operation) {
    if (!active()) {
        return false;
    }

    const auto cancelled = *gesture;
    // End before the inverse setter can notify listeners. Recursive cancellation
    // cannot repeat the inverse or consume a newly started gesture.
    gesture.reset();
    history.end(*this);
    operation.advance();
    return cancelled.before == cancelled.after || operation.assign(cancelled.binding, cancelled.before);
}

bool ParameterEdits::begin(int index) {
    Operation operation(*this);
    const bool began = start(index, operation);
    if (began) {
        operation.notify();
    }
    return began;
}

bool ParameterEdits::update(double value) {
    Operation operation(*this);
    const bool updated = move(value, operation);
    if (updated) {
        operation.notify();
    }
    return updated;
}

bool ParameterEdits::commit() {
    Operation operation(*this);
    const bool committed = finish(operation);
    if (committed) {
        operation.notify();
    }
    return committed;
}

bool ParameterEdits::cancel() {
    Operation operation(*this);
    const bool cancelled = restore(operation);
    if (cancelled) {
        operation.notify();
    }
    return cancelled;
}

bool ParameterEdits::setValue(int index, double value) {
    Operation operation(*this);
    if (!std::isfinite(value) || !start(index, operation)) {
        return false;
    }

    const bool updated = move(value, operation);
    if (!operation.valid()) {
        return false;
    }
    const bool committed = finish(operation);
    if (committed) {
        operation.notify();
    }
    return updated && committed;
}

ParameterEdits::Counts ParameterEdits::operationCounts() const {
    return lifetime->counts;
}

bool ParameterEdits::changed() const {
    return active() && gesture->before != gesture->after;
}

void ParameterEdits::retire() {
    Operation operation(*this);
    restore(operation);
}

}
