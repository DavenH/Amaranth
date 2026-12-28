#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/VertCube.h>
#include <Inter/PanelState.h>
#include <Inter/VertexPropertySpec.h>

#include "EraseSelectedCommand.h"
#include "GraphicRefreshRoute.h"

class CollisionDetector;

namespace CycleQt {

class VertexScalarSourceSlot;
class VertexScalarContextPublisher;

// Immutable source policy, scalar-frame targets and logical selection have
// independent ownership: inspector focus can retain one view's frames while
// another view changes the same mesh's logical selection.
struct VertexScalarContext {
    struct CheckedPoint {
        int index { -1 };
        Vertex* expected {};
    };

    struct CheckedCube {
        int index { -1 };
        VertCube* expected {};
        std::array<CheckedPoint, VertCube::numVerts> corners;
    };

    using Limits = std::array<juce::Range<float>, Vertex::numElements>;
    using IndexLookup = std::function<int(Vertex*)>;
    using CubeIndexLookup = std::function<int(VertCube*)>;
    using Context = std::shared_ptr<const VertexScalarContext>;
    using Source = std::weak_ptr<const VertexScalarSourceSlot>;

    struct Preparation {
        bool prepared {};
        bool globalRefresh {};
        GraphicRefreshRoute graphics { GraphicRefreshRoute::Target };
        std::shared_ptr<const void> preparedProduct;
    };

    struct SourceFacts {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        VertexPropertySpec spec;
        Limits limits;
        bool wrapsPhase {};
        bool hiddenDimensions {};
        std::function<void(bool)> detail;
        std::function<Preparation(bool)> prepare;
        std::function<void()> acceptedValue;
        std::function<void()> valueCompleted;
        std::function<Preparation()> gainValue;
        std::function<Preparation()> gainEnd;
        std::shared_ptr<CollisionDetector> collision;
        GraphicRefreshRoute guideGraphics { GraphicRefreshRoute::Global };
    };

    struct ScalarTargets {
        std::vector<VertexFrame> targets;
        std::vector<CheckedPoint> checked;
    };

    struct LogicalSelection {
        std::vector<Vertex*> logical;
        std::vector<CheckedPoint> checked;
        std::vector<CheckedCube> owners;
        std::vector<int> firstOwners;
        std::vector<VertCube*> gainOwners;
    };

    struct Observer {
        std::function<void(Context)> focused;
        std::function<void(Context)> selectionChanged;
        std::function<void(const MeshLibrary::LayerTarget&)> retired;
        std::function<void(Context)> prepared;
        // Resolved once when a publisher connects, leaving ordinary event
        // consumers independent of publisher identity and lifecycle machinery.
        std::function<Observer(Source)> bindSource;
    };

    static Context capture(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const std::vector<Vertex*>& logical, const std::vector<VertexFrame>& targets,
            const IndexLookup& indexOf, VertexPropertySpec spec, const Limits& limits,
            bool wrapsPhase, bool hiddenDimensions,
            std::function<void(bool)> detail, std::function<Preparation(bool)> prepare,
            std::function<void()> acceptedValue = {}, const CubeIndexLookup& cubeIndexOf = {},
            std::function<Preparation()> gainValue = {}, std::function<Preparation()> gainEnd = {},
            std::shared_ptr<CollisionDetector> collision = {},
            std::function<void()> valueCompleted = {},
            GraphicRefreshRoute guideGraphics = GraphicRefreshRoute::Global);
    static Context composeSelection(const Context& source, const Context& selection);
    bool admitted(MeshLibrary& library) const;
    // Detail restoration uses the still-current source storage after admission
    // was revoked, without admitting an old write or summary packet.
    bool storageCurrent(MeshLibrary& library) const;
    bool sameBinding(const VertexScalarContext& other) const;
    const std::shared_ptr<const SourceFacts>& sourceProduct() const { return sourceData; }
    const std::shared_ptr<const ScalarTargets>& scalarProduct() const { return scalarData; }
    const std::shared_ptr<const LogicalSelection>& logicalProduct() const { return logicalData; }

private:
    struct Admission {
        Source source;
        std::uint64_t epoch {};
    };

    friend class VertexScalarContextPublisher;
    friend class VertexScalarSourceSlot;
    VertexScalarContext(std::shared_ptr<const SourceFacts> source,
                        std::shared_ptr<const ScalarTargets> scalar,
                        std::shared_ptr<const LogicalSelection> selection,
                        std::optional<Admission> pin = {});
    static Context attach(Context context, const Source& source, std::uint64_t epoch);

    std::shared_ptr<const SourceFacts> sourceData;
    std::shared_ptr<const ScalarTargets> scalarData;
    std::shared_ptr<const LogicalSelection> logicalData;
    std::optional<Admission> admission;

public:
    const MeshLibrary::LayerTarget& target;
    Mesh* const& mesh;
    const std::vector<Vertex*>& logical;
    const std::vector<VertexFrame>& targets;
    const std::vector<CheckedPoint>& checked;
    const std::vector<CheckedPoint>& logicalChecked;
    const std::vector<CheckedCube>& owners;
    const std::vector<int>& firstOwners;
    const std::vector<VertCube*>& gainOwners;
    const std::shared_ptr<CollisionDetector>& collision;
    const VertexPropertySpec& spec;
    const Limits& limits;
    const bool& wrapsPhase;
    const bool& hiddenDimensions;
    const std::function<void(bool)>& detail;
    const std::function<Preparation(bool)>& prepare;
    const std::function<void()>& acceptedValue;
    const std::function<void()>& valueCompleted;
    const std::function<Preparation()>& gainValue;
    const std::function<Preparation()>& gainEnd;
    const GraphicRefreshRoute& guideGraphics;
};

// Captured inspector policy, independent of the view which publishes its
// checked logical selection and moving-frame context.
struct VertexScalarSource {
    VertexPropertySpec spec;
    VertexScalarContext::Limits limits;
    std::function<void(bool)> detail;
    std::function<VertexScalarContext::Preparation(bool)> prepare;
    std::function<VertexScalarContext::Preparation()> gainValue;
    std::function<VertexScalarContext::Preparation()> gainEnd;
    std::function<bool()> active;
    GraphicRefreshRoute guideGraphics { GraphicRefreshRoute::Global };
};

// One serialized publisher identity. Weak admission pins revoke even an in-place
// topology edit whose durable target and Mesh address remain the same.
class VertexScalarSourceSlot final {
public:
    const VertexScalarContext::Context& context() const { return current; }
    bool admits(std::uint64_t value) const { return ownerAlive && epoch == value; }
    bool alive() const { return ownerAlive; }
    bool canSelectedCommand(SelectedCommandKind kind,
                            const VertexScalarContext::Context& context, MeshLibrary& library) const;
    bool performSelectedCommand(SelectedCommandKind kind,
                                const VertexScalarContext::Context& context, MeshLibrary& library) const;
    bool canEraseSelected(const VertexScalarContext::Context& context, MeshLibrary& library) const;
    bool eraseSelected(const VertexScalarContext::Context& context, MeshLibrary& library) const;

private:
    friend class VertexScalarContextPublisher;
    bool accepts(const VertexScalarContext::Context& context, MeshLibrary& library) const;

    VertexScalarContext::Context current;
    VertexScalarContext::Context retired;
    VertexScalarContext::Observer observer;
    std::array<std::optional<SelectedCommand>, selectedCommandKinds.size()> selectedCommands;
    std::uint64_t epoch {};
    bool ownerAlive { true };
};

// Preparation replaces products in O(1). Semantic focus/selection notifications
// are separate; quiet retirement revokes admission before storage mutations.
class VertexScalarContextPublisher final {
public:
    class PreparedReceipt final {
    public:
        PreparedReceipt() = default;
        [[nodiscard]] bool current() const;

    private:
        friend class VertexScalarContextPublisher;
        PreparedReceipt(std::shared_ptr<VertexScalarSourceSlot> source,
                        VertexScalarContext::Context context, std::uint64_t epoch);

        std::shared_ptr<VertexScalarSourceSlot> source;
        VertexScalarContext::Context context;
        std::uint64_t epoch {};
    };

    VertexScalarContextPublisher();
    ~VertexScalarContextPublisher();
    VertexScalarContextPublisher(const VertexScalarContextPublisher&) = delete;
    VertexScalarContextPublisher& operator=(const VertexScalarContextPublisher&) = delete;

    void observe(VertexScalarContext::Observer next);
    void setSelectedCommand(SelectedCommandKind kind, SelectedCommand command);
    void setEraseCommand(EraseSelectedCommand command);
    // Quiet product installation and checked delivery share this publisher's
    // existing identity/epoch; ordinary prepare retains synchronous ordering.
    [[nodiscard]] PreparedReceipt install(VertexScalarContext::Context context);
    static bool notifyPrepared(PreparedReceipt receipt);
    void prepare(VertexScalarContext::Context context);
    void notify(bool focused = false) const;
    void retire();
    void retireQuiet();
    std::function<void()> acceptedFeedback(const MeshLibrary::LayerTarget& target,
                                          std::function<void()> callback);
    VertexScalarContext::Context context() const { return source->context(); }

private:
    static bool isCurrent(const PreparedReceipt& receipt);
    static PreparedReceipt installAttached(const std::shared_ptr<VertexScalarSourceSlot>& slot,
                                          VertexScalarContext::Context context);
    static void notifyRetired(const std::shared_ptr<VertexScalarSourceSlot>& slot);

    std::shared_ptr<VertexScalarSourceSlot> source;
    std::shared_ptr<std::function<void()>> accepted;
    MeshLibrary::LayerTarget acceptedTarget;
};

}
