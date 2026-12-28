#include <utility>

#include "JuceHeader.h"
#include "SessionHistory.h"

namespace CycleQt {

struct SessionHistory::State {
    bool alive { true };
    bool clearing {};
    bool replaying {};
    bool untrackedModified {};
    std::uint64_t generation {};
    std::uint64_t gestureSerial {};
    std::uint64_t currentToken {};
    std::uint64_t nextToken {};
    Counts counts;
    Gesture* gesture {};
    ScopeFactory scope;
    std::shared_ptr<juce::UndoManager> manager { std::make_shared<juce::UndoManager>() };
};

class SessionHistory::Transaction final : public juce::UndoableAction {
public:
    Transaction(State& owner, std::unique_ptr<Action> action) :
            owner       (owner)
        ,   action      (std::move(action))
        ,   generation  (owner.generation)
        ,   beforeToken (owner.currentToken)
        ,   afterToken  (owner.nextToken + 1) {
        ++owner.counts.liveActions;
    }

    ~Transaction() override {
        --owner.counts.liveActions;
    }

    bool perform() override {
        if (!valid() || owner.currentToken != beforeToken) {
            return false;
        }
        if (!alreadyApplied && !action->perform()) {
            return false;
        }
        if (!valid()) {
            return false;
        }
        alreadyApplied = false;
        owner.currentToken = afterToken;
        return true;
    }

    bool undo() override {
        if (!valid() || owner.currentToken != afterToken || !action->undo()) {
            return false;
        }
        if (!valid()) {
            return false;
        }
        owner.currentToken = beforeToken;
        return true;
    }

private:
    bool valid() const {
        return owner.alive && owner.generation == generation;
    }

    bool alreadyApplied { true };
    State& owner;
    std::unique_ptr<Action> action;
    std::uint64_t generation;
    std::uint64_t beforeToken;
    std::uint64_t afterToken;
};

SessionHistory::Operation::Operation(std::shared_ptr<State> state) :
        state      (std::move(state))
    ,   generation (this->state->generation)
    ,   scope      (this->state->scope ? this->state->scope() : nullptr) {
}

bool SessionHistory::Operation::valid() const {
    return state->alive && state->generation == generation;
}

bool SessionHistory::Operation::retiring() const {
    return state->clearing || !state->alive;
}

SessionHistory::SessionHistory(ScopeFactory scope) : state(std::make_shared<State>()) {
    state->scope = std::move(scope);
}

SessionHistory::~SessionHistory() {
    const auto lifetime = state;
    clear();
    lifetime->alive = false;
    lifetime->scope = {};
    lifetime->manager.reset();
}

SessionHistory::Operation SessionHistory::operation() const {
    return Operation(state);
}

bool SessionHistory::begin(Gesture& candidate) {
    if (active() || state->clearing || state->replaying || !state->alive) {
        return false;
    }
    ++state->gestureSerial;
    state->gesture = &candidate;
    return true;
}

bool SessionHistory::commit(Gesture& candidate, std::unique_ptr<Action> action, const std::string& description) {
    const auto lifetime = state;
    const auto serial = lifetime->gestureSerial;
    const auto guard = operation();
    if (!guard.valid() || lifetime->gestureSerial != serial || lifetime->gesture != &candidate
            || lifetime->clearing || lifetime->replaying) {
        return false;
    }

    if (action != nullptr) {
        if (!action->isApplied() || !guard.valid()) {
            return false;
        }
        const auto manager = lifetime->manager;
        manager->beginNewTransaction();
        if (!manager->perform(new Transaction(*lifetime, std::move(action)),
                juce::String::fromUTF8(description.c_str())) || !guard.valid()) {
            return false;
        }
        ++lifetime->nextToken;
        ++lifetime->counts.entries;
    }

    lifetime->gesture = nullptr;
    return true;
}

bool SessionHistory::end(Gesture& candidate) {
    if (state->gesture != &candidate) {
        return false;
    }
    state->gesture = nullptr;
    return true;
}

bool SessionHistory::replay(bool forward) {
    if (!(forward ? canRedo() : canUndo())) {
        return false;
    }
    const auto lifetime = state;
    const auto guard = operation();

    // A synchronous owner listener may clear/destroy the session. Retain the
    // executing manager (and action), not its retired domain owners.
    const auto manager = lifetime->manager;
    const juce::ScopedValueSetter<bool> replaying(lifetime->replaying, true);
    // JUCE reports an existing transaction even when its action rejects replay.
    const auto previousToken = lifetime->currentToken;
    const bool replayed = forward ? manager->redo() : manager->undo();
    return replayed && guard.valid() && lifetime->currentToken != previousToken;
}

bool SessionHistory::undo() {
    return replay(false);
}

bool SessionHistory::redo() {
    return replay(true);
}

bool SessionHistory::canUndo() const {
    return !active() && !state->clearing && !state->replaying && state->alive && state->manager->canUndo();
}

bool SessionHistory::canRedo() const {
    return !active() && !state->clearing && !state->replaying && state->alive && state->manager->canRedo();
}

std::string SessionHistory::undoDescription() const {
    return state->manager->getUndoDescription().toStdString();
}

std::string SessionHistory::redoDescription() const {
    return state->manager->getRedoDescription().toStdString();
}

bool SessionHistory::active() const {
    return state->gesture != nullptr;
}

bool SessionHistory::modified() const {
    return state->untrackedModified || state->currentToken != 0 || (active() && state->gesture->changed());
}

SessionHistory::Counts SessionHistory::operationCounts() const {
    return state->counts;
}

void SessionHistory::markModified() {
    state->untrackedModified = true;
}

void SessionHistory::clear() {
    const auto lifetime = state;
    ++lifetime->generation;
    if (lifetime->clearing) {
        return;
    }
    lifetime->clearing = true;
    auto* gesture = std::exchange(lifetime->gesture, nullptr);

    // Retire JUCE's abandoned redo stash too. An executing manager is released
    // only on unwind; its generation fence forbids all further target access.
    lifetime->manager = std::make_shared<juce::UndoManager>();
    lifetime->currentToken = 0;
    lifetime->untrackedModified = false;
    if (gesture != nullptr) {
        gesture->retire();
    }
    lifetime->clearing = false;
}

}
