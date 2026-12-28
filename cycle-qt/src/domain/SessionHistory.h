#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace CycleQt {

// One control-thread history per session. Targets survive clear(); services
// borrow the history. In-flight operations retain bookkeeping, not the session.
class SessionHistory final {
    struct State;

public:
    using ScopeFactory = std::function<std::shared_ptr<void>()>;

    class Action {
    public:
        virtual ~Action() = default;
        virtual bool isApplied() const = 0;
        virtual bool perform() = 0;
        virtual bool undo() = 0;
    };

    class Gesture {
    public:
        virtual ~Gesture() = default;
        virtual bool changed() const = 0;
        virtual void retire() = 0;
    };

    struct Counts {
        std::size_t entries {};
        std::size_t liveActions {};
    };

    class Operation final {
    public:
        Operation(const Operation&) = delete;
        Operation& operator=(const Operation&) = delete;
        bool valid() const;
        bool retiring() const;

    private:
        friend class SessionHistory;
        explicit Operation(std::shared_ptr<State> state);

        std::shared_ptr<State> state;
        std::uint64_t generation;
        std::shared_ptr<void> scope;
    };

    explicit SessionHistory(ScopeFactory scope = {});
    ~SessionHistory();

    SessionHistory(const SessionHistory&) = delete;
    SessionHistory& operator=(const SessionHistory&) = delete;

    Operation operation() const;
    bool begin(Gesture& gesture);
    bool commit(Gesture& gesture, std::unique_ptr<Action> action, const std::string& description = {});
    bool end(Gesture& gesture);
    bool undo();
    bool redo();
    void clear();
    void markModified();

    bool canUndo() const;
    bool canRedo() const;
    std::string undoDescription() const;
    std::string redoDescription() const;
    bool active() const;
    bool modified() const;
    Counts operationCounts() const;

private:
    class Transaction;
    bool replay(bool forward);

    std::shared_ptr<State> state;
};

}
