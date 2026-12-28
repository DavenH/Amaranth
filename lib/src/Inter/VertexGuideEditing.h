#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "../Curve/Mesh/Vertex.h"
#include "../Curve/Mesh/VertexValueBatch.h"

class Mesh;
class VertCube;

// Quiet authoring operations; hosts own checked identity, history and preparation.
class VertexGuideEditing final {
public:
    using Gains = std::array<float, Vertex::numElements>;

    enum class Phase { Value, Down, End };

    struct Effects {
        bool reduceDetail {};
        bool updateRaw {};
        bool restoreDetail {};
    };

    struct GainContext {
        const std::vector<VertCube*>& firstOwners;
        bool applicable {};
        bool guideIsNull { true };
    };

    struct GainResult {
        bool accepted {};
        bool enabled {};
        bool changed {};
        std::size_t ownerVisits {};
        std::size_t writes {};
        Effects effects;
    };

    struct Summary {
        Gains gains;
        std::optional<std::array<int, Vertex::numElements>> channels;
    };

    struct Mapping {
        VertCube* cube {};
        int channel { -1 };
    };

    struct AssignmentStep {
        VertCube* cube {};
        int before { -1 };
        int after { -1 };
        VertexValueBatch sharpness;
    };

    struct AssignmentPacket {
        int dimension { -1 };
        std::vector<AssignmentStep> steps;

        bool changed() const;
        // Pointers must be admitted by the host; expected-value failures roll back.
        bool apply(VertexValueBatch::Direction direction) const;
    };

    VertexGuideEditing();
    Summary summarize(const std::vector<Vertex*>& logical, const std::optional<Gains>& closestGains,
                      bool hiddenDimensions);
    GainResult gainEvent(Phase phase, int dimension, double value, const GainContext& context);

    static Gains gains(const VertCube& cube);
    static std::vector<VertCube*> firstOwners(const std::vector<Vertex*>& logical);
    static std::vector<Mapping> captureMappings(const std::vector<Vertex*>& logical, int dimension);
    static std::vector<Mapping> captureMappings(const std::vector<VertCube*>& owners, int dimension);
    // Original perform recipe, returning a complete already-applied inverse packet.
    static std::optional<AssignmentPacket> assign(Mesh& mesh, const std::vector<Mapping>& owners,
                                                int channel, int dimension);
    // C1's existing inverse deliberately restores mappings only, including aliases.
    static void restoreMappings(Mesh& mesh, const std::vector<Mapping>& before, int dimension);

private:
    Gains previousGains;
};
