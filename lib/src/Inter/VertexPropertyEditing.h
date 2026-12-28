#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <vector>

#include "../Curve/Mesh/Vertex.h"
#include "../Curve/Mesh/VertexValueBatch.h"

class CollisionDetector;
class Mesh;
class VertexFrame;

// Serialized authoring-thread state; the caller owns mesh/selection/collision lifecycle.
class VertexPropertyEditing final {
public:
    using Values = std::array<float, Vertex::numElements>;
    using Applicability = std::array<bool, Vertex::numElements>;

    struct SelectionSummary {
        Values values {};
        Applicability applicable {};
        Vertex* firstVertex {};
        bool empty { true };
    };

    struct CubeFeedback {
        Vertex* vertex {};
        VertCube* cube {};
    };

    struct Context {
        const std::vector<VertexFrame>& targets;
        Mesh* mesh;
        CollisionDetector& collision;
        juce::Range<float> limits;
        bool applicable { true };
    };

    using ScalarWrite = VertexValueBatch::ScalarWrite;
    using Direction = VertexValueBatch::Direction;
    using WritePacket = VertexValueBatch;

    enum class Status { Accepted, NotApplicable, InvalidValue, Collision };
    enum class Phase { Down, Value, End };

    struct Effects {
        bool reduceDetail {};
        bool refresh {};
        bool restoreDetail {};
        bool completeValue {};
        bool prepare {};
    };

    struct Result {
        Status status { Status::NotApplicable };
        double controlValue {};
        std::uint32_t changedFields {};
        bool refreshSelectedCube {};
        // Accepted packets describe writes already applied by setValue.
        WritePacket packet;

        bool accepted() const { return status == Status::Accepted; }
    };

    SelectionSummary summarize(
            const std::vector<Vertex*>& selected,
            const Applicability& applicable,
            bool wrapsPhase);
    Result setValue(int dimension, double value, const Context& context);

    static Effects phaseEffects(Phase phase, bool realtime, Status valueStatus = Status::Accepted);

    static CubeFeedback selectedCube(
            const std::vector<Vertex*>& selected,
            const std::set<VertCube*>& lines);

private:
    // Deliberately float: subsequent double-valued offsets use the original narrowed baseline.
    Values previousValues {};
};
