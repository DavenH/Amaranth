#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include "SessionHistory.h"

namespace CycleQt {

// Stable model facts only: no projection, Slider, effect-kind dispatch or value
// cache. The setter owns engine synchronization and reports model acceptance,
// not whether the DSP sink considers an accepted command significant.
class ParameterEdits final : private SessionHistory::Gesture {
public:
    struct Change {
        bool accepted {};
        bool targetChanged {};
    };

    // Durable access is independent of the current UI selection. Live admission
    // may retire a gesture; its inverse and history still use the captured target.
    struct Binding {
        std::function<std::optional<double>()> read;
        std::function<Change(double)> assign;
        std::function<bool()> canContinue;
    };

    struct Model {
        int count {};
        std::function<double(int)> get;
        std::function<Change(int, double)> set;
        // When supplied, capture once instead of using indexed get/set. Accepted
        // writes are read back to retain the owner's actual scalar precision.
        std::function<std::optional<Binding>(int)> bind;
    };

    struct Counts {
        std::size_t reads {};
        std::size_t writes {};
    };

    ParameterEdits(SessionHistory& history, Model model, std::function<void()> publish = {});
    ~ParameterEdits() override;

    ParameterEdits(const ParameterEdits&) = delete;
    ParameterEdits& operator=(const ParameterEdits&) = delete;

    bool begin(int index);
    // Finite control inputs are clamped to [0, 1]. Updates/discrete edits return
    // true for a completed model change, false if an owner callback retires it.
    // An unchanged commit still ends the gesture.
    bool update(double value);
    bool commit();
    bool cancel();
    // A discrete edit is refused while any session gesture is active.
    bool setValue(int index, double value);

    bool active() const { return gesture.has_value(); }
    Counts operationCounts() const;

private:
    class Action;
    class Operation;

    struct Lifetime {
        bool alive { true };
        std::uint64_t generation {};
        Counts counts;
    };

    struct Delta {
        Binding binding;
        double before;
        double after;
        bool readAcceptedValue {};
    };

    std::optional<Binding> bind(int index) const;
    bool start(int index, Operation& operation);
    bool canContinue(Operation& operation);
    bool move(double value, Operation& operation);
    bool acceptValue(const Delta& previous, Operation& operation);
    bool finish(Operation& operation);
    bool restore(Operation& operation);
    bool changed() const override;
    void retire() override;

    SessionHistory& history;
    const Model model;
    const std::function<void()> publish;
    std::shared_ptr<Lifetime> lifetime { std::make_shared<Lifetime>() };
    std::optional<Delta> gesture;
};

}
