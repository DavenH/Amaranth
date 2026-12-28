#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <UI/AsyncUIUpdateIntent.h>

class CycleEngineBootstrap;

namespace CycleQt {

// One session's morph input receipt and coalesced detail requests. The existing
// graphic coordinator alone executes those requests; morph values have no undo gesture.
class MorphDragState final {
    struct Lifetime;

public:
    using Token = std::uint64_t;

    MorphDragState(CycleEngineBootstrap& engine, std::function<void()> changed);
    ~MorphDragState();
    MorphDragState(const MorphDragState&) = delete;
    MorphDragState& operator=(const MorphDragState&) = delete;

    // Vertex Time/Red/Blue identifiers, or CycleMorphDocument::panDimension.
    Token begin(int dimension, const std::function<void(Token)>& accepted = {});
    [[nodiscard]] bool tokenCurrent(Token token) const;
    [[nodiscard]] std::optional<int> dimension(Token token) const;
    bool finish(Token token);
    void reconcile();
    // Revoke input/requests, run the retiring provider's terminal cleanup, then
    // notify observers. Cleanup may publish a successor or destroy this owner.
    void retire(const std::function<void()>& beforeNotify = {});
    AsyncUIUpdateIntent::Pending take();
    [[nodiscard]] bool pending() const { return m_intent.pending(); }

private:
    struct Facts {
        std::uint64_t loadGeneration {};
        int primaryAxis {};
        bool sampleMode {};
    };

    struct Lease {
        Token token {};
        int dimension {};
        Facts facts;
        bool detailEligible {};
    };

    [[nodiscard]] Facts facts() const;
    [[nodiscard]] bool matches(Token token) const;
    [[nodiscard]] bool factsCurrent() const;
    static Token checkedToken(const std::shared_ptr<Lifetime>& lifetime, Token token);
    void complete();

    CycleEngineBootstrap& m_engine;
    std::function<void()> m_changed;
    std::shared_ptr<Lifetime> m_lifetime;
    AsyncUIUpdateIntent m_intent;
    std::optional<Lease> m_lease;
    Token m_nextToken {};
};

}
