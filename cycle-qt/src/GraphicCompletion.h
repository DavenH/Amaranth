#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QObject>

#include <App/CycleMorphDocument.h>
#include <App/GraphicProductsSource.h>

namespace CycleQt {

struct CompletedGraphicRound {
    CycleMorphDocument::Snapshot morph;
    std::optional<float> displayProgress;
    std::uint64_t loadGeneration {};
    std::uint64_t authoredInputRevision {};
    std::array<std::uint64_t, 3> envelopeRevisions {};
    std::array<std::uint64_t, 3> guideEnvelopeRevisions {};
    std::optional<GraphicProductsSource::IrRawReceipt> irRaw;
    std::shared_ptr<const GraphicProductsSource::Columns> columns;
    std::shared_ptr<const GraphicProductsSource::TimeColumns> timeColumns;
    GraphicProductsSource::Status status { GraphicProductsSource::Status::Empty };
    bool columnsChanged {};
    bool timeColumnsChanged {};
    bool positionChanged {};
    bool playbackPosition {};
    bool morphRefresh {};
};

// The existing product coordinator's serialized completion handoff. Participants
// install owning products without notifications, then deliver checked receipts.
// Domain intent and preparation policy stay with the participating source owner.
class GraphicCompletion final {
    struct Slot;
    struct State;

public:
    using Round = std::shared_ptr<const CompletedGraphicRound>;
    using Callback = std::function<void(const Round&)>;

    enum class Phase { Source, Decoration };

    class Subscription final {
    public:
        ~Subscription();
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;

    private:
        friend class GraphicCompletion;
        explicit Subscription(std::shared_ptr<Slot> slot);
        std::shared_ptr<Slot> m_slot;
    };

    class Delivery final {
    public:
        const Round& round() const { return m_round; }

    private:
        friend class GraphicCompletion;
        Round m_round;
        std::vector<std::shared_ptr<Slot>> m_slots;
    };

    GraphicCompletion();
    ~GraphicCompletion();
    std::unique_ptr<Subscription> subscribe(QObject& owner, Callback prepare, Callback publish,
                                          Phase phase = Phase::Source);
    Delivery prepare(CompletedGraphicRound facts);
    void publish(const Delivery& delivery);
    bool current(const Round& round) const;
    Round completed() const;
    void invalidate();
    void retire();

private:
    std::shared_ptr<State> m_state;
};

}
