#include "Nodes/Trimesh/Model/TrimeshVertexEditCore.h"

#include "Graph/InteractionComplexityDiagnostics.h"

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MorphDimensions.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Mesh/VertexValueEdit.h>
#include <Curve/Mesh/VertCube.h>

#include <cmath>
#include <utility>

namespace CycleV2 {

namespace {

const Vertex* vertexAt(const Mesh& mesh, int index) {
    const auto& vertices = mesh.getVerts();
    return isPositiveAndBelow(index, (int) vertices.size())
            ? vertices[(size_t) index]
            : nullptr;
}

Vertex* vertexAt(Mesh& mesh, int index) {
    return const_cast<Vertex*>(vertexAt(static_cast<const Mesh&>(mesh), index));
}

template<typename Operation>
void forLogicalCorner(Vertex& reference, int replicatedPoles, Operation operation) {
    if (replicatedPoles == 0) {
        operation(reference);
        return;
    }
    for (auto* cube : reference.owners) {
        InteractionComplexityDiagnostics::recordMeshEditOwnerVisit();
        const int selected = cube->indexOf(&reference);
        for (int corner = 0; corner < 8; ++corner) {
            if (((corner ^ selected) & ~replicatedPoles) == 0) {
                operation(*cube->getVertex(corner));
            }
        }
    }
}

float averageGuideGain(const Vertex& vertex, int valueIndex) {
    float sum {};
    int count {};
    for (const auto* owner : vertex.owners) {
        InteractionComplexityDiagnostics::recordMeshEditOwnerVisit();
        if (owner != nullptr) {
            sum += owner->guideCurveGainAt(valueIndex);
            ++count;
        }
    }
    return count > 0 ? sum / (float) count : 0.5f;
}

}

TrimeshVertexEditDelta TrimeshVertexEditDelta::inverse() const {
    TrimeshVertexEditDelta result = *this;
    for (auto& change : result.changes) {
        const auto inverse = VertexValueDelta { valueIndex, change.before, change.after }.inverse();
        change.before = inverse.before;
        change.after = inverse.after;
    }
    return result;
}

TrimeshCubeCurveEdit TrimeshCubeCurveEdit::inverse() const {
    TrimeshCubeCurveEdit result = *this;
    std::swap(result.before, result.after);
    return result;
}

std::optional<TrimeshVertexEditDelta> TrimeshVertexEditCore::prepareVertexValue(
        const Mesh& mesh,
        int vertexIndex,
        const juce::String& parameterId,
        float value,
        int dimensionCount) {
    const Vertex* vertex = vertexAt(mesh, vertexIndex);
    const int element = valueIndex(parameterId);
    const auto dimensions = MorphDimensions::trimesh(dimensionCount);
    const bool morphCoordinate = element == Vertex::Time || element == Vertex::Red || element == Vertex::Blue;
    if (vertex == nullptr || element < 0 || (morphCoordinate && !dimensions.active(element))) {
        return std::nullopt;
    }

    const auto scalar = VertexValueEdit::prepareAbsolute(
            *vertex, element, value, { 0.f, 1.f });
    if (!scalar.has_value()) {
        return std::nullopt;
    }

    TrimeshVertexEditDelta delta;
    delta.vertexIndex = vertexIndex;
    delta.valueIndex = element;
    delta.replicatedPoles = ~dimensions.cornerMask() & 7;
    if (scalar->changed()) {
        delta.changes.push_back({ -1, scalar->before, scalar->after });
    }
    return delta;
}

std::optional<TrimeshVertexEditDelta> TrimeshVertexEditCore::prepareGuideGain(
        const Mesh& mesh,
        int vertexIndex,
        const juce::String& parameterId,
        float value) {
    const Vertex* vertex = vertexAt(mesh, vertexIndex);
    const int element = valueIndex(parameterId);
    if (vertex == nullptr || element < 0 || vertex->owners.isEmpty()) {
        return std::nullopt;
    }

    TrimeshVertexEditDelta delta;
    delta.target = TrimeshVertexEditTarget::GuideGain;
    delta.vertexIndex = vertexIndex;
    delta.valueIndex = element;
    const float offset = jlimit(0.f, 1.f, value)
            - averageGuideGain(*vertex, element);
    for (int ordinal = 0; ordinal < vertex->owners.size(); ++ordinal) {
        InteractionComplexityDiagnostics::recordMeshEditOwnerVisit();
        const auto* owner = vertex->owners[ordinal];
        if (owner == nullptr) {
            continue;
        }
        const float before = owner->guideCurveGainAt(element);
        const float after = jlimit(0.f, 1.f, before + offset);
        if (before != after) {
            delta.changes.push_back({ ordinal, before, after });
        }
    }
    return delta;
}

std::optional<TrimeshCubeCurveEdit> TrimeshVertexEditCore::prepareCubeCurve(
        const VertCube& cube,
        float averageValue) {
    static_assert(VertCube::numVerts == 8, "Cube Curve edit needs eight corners");
    TrimeshCubeCurveEdit edit;
    for (int index = 0; index < (int) edit.before.size(); ++index) {
        const Vertex* vertex = cube.getVertex(index);
        if (vertex == nullptr) {
            return std::nullopt;
        }
        edit.before[(size_t) index] = vertex->values[Vertex::Curve];
    }

    const float target = jlimit(0.f, 1.f, averageValue);
    float sum {};
    for (float value : edit.before) {
        sum += value;
    }
    const float currentAverage = sum / (float) edit.before.size();
    const bool alreadyAtTarget = target == 0.f || target == 1.f
            ? currentAverage == target
            : std::abs(currentAverage - target) < 0.000001f;
    if (alreadyAtTarget) {
        edit.after = edit.before;
        return edit;
    }
    float lowerOffset = -1.f;
    float upperOffset = 1.f;
    for (int iteration = 0; iteration < 28; ++iteration) {
        const float midpoint = (lowerOffset + upperOffset) * 0.5f;
        sum = 0.f;
        for (float value : edit.before) {
            sum += jlimit(0.f, 1.f, value + midpoint);
        }
        if (sum / (float) edit.before.size() < target) {
            lowerOffset = midpoint;
        } else {
            upperOffset = midpoint;
        }
    }
    const float offset = target == 0.f
            ? -1.f
            : target == 1.f
                    ? 1.f
                    : (lowerOffset + upperOffset) * 0.5f;
    for (size_t index = 0; index < edit.after.size(); ++index) {
        edit.after[index] = jlimit(0.f, 1.f, edit.before[index] + offset);
    }
    return edit;
}

bool TrimeshVertexEditCore::apply(
        Mesh& mesh,
        const TrimeshVertexEditDelta& delta) {
    if (!canApply(mesh, delta)) {
        return false;
    }
    Vertex* vertex = vertexAt(mesh, delta.vertexIndex);
    if (delta.target == TrimeshVertexEditTarget::VertexValue) {
        if (delta.changes.empty()) {
            return true;
        }
        const auto& change = delta.changes.front();
        const VertexValueDelta value { delta.valueIndex, change.before, change.after };
        forLogicalCorner(*vertex, delta.replicatedPoles, [&](Vertex& logical) {
            VertexValueEdit::apply(logical, value);
        });
        return true;
    }

    for (const auto& change : delta.changes) {
        InteractionComplexityDiagnostics::recordMeshEditOwnerVisit();
        vertex->owners[change.ownerOrdinal]
                ->guideCurveGainAt(delta.valueIndex) = change.after;
    }
    return true;
}

bool TrimeshVertexEditCore::apply(
        VertCube& cube,
        const TrimeshCubeCurveEdit& edit) {
    for (int index = 0; index < (int) edit.before.size(); ++index) {
        const Vertex* vertex = cube.getVertex(index);
        if (vertex == nullptr
                || vertex->values[Vertex::Curve] != edit.before[(size_t) index]) {
            return false;
        }
    }
    for (int index = 0; index < (int) edit.after.size(); ++index) {
        cube.getVertex(index)->values[Vertex::Curve] = edit.after[(size_t) index];
    }
    return true;
}

bool TrimeshVertexEditCore::canApply(
        const Mesh& mesh,
        const TrimeshVertexEditDelta& delta) {
    const Vertex* vertex = vertexAt(mesh, delta.vertexIndex);
    if (vertex == nullptr || !isPositiveAndBelow(delta.valueIndex, Vertex::numElements)) {
        return false;
    }
    if (delta.target == TrimeshVertexEditTarget::VertexValue) {
        if (delta.changes.empty()) {
            return true;
        }
        if (delta.changes.size() > 1) {
            return false;
        }
        const auto& change = delta.changes.front();
        return change.ownerOrdinal == -1 && VertexValueEdit::canApply(
                *vertex, { delta.valueIndex, change.before, change.after });
    }

    if (delta.target == TrimeshVertexEditTarget::VertexValue && delta.changed()) {
        bool consistent = true;
        forLogicalCorner(*const_cast<Vertex*>(vertex), delta.replicatedPoles, [&](const Vertex& logical) {
            consistent &= logical.values[delta.valueIndex] == delta.changes.front().before;
        });
        if (!consistent) {
            return false;
        }
    }
    int previousOrdinal = -1;
    for (const auto& change : delta.changes) {
        if (!isPositiveAndBelow(change.ownerOrdinal, vertex->owners.size())) {
            return false;
        }
        if (change.ownerOrdinal <= previousOrdinal) {
            return false;
        }
        previousOrdinal = change.ownerOrdinal;
        InteractionComplexityDiagnostics::recordMeshEditOwnerVisit();
        const auto* owner = vertex->owners[change.ownerOrdinal];
        if (owner == nullptr
                || owner->guideCurveGainAt(delta.valueIndex) != change.before) {
            return false;
        }
    }

    return true;
}

std::optional<TrimeshVertexEditDelta> TrimeshVertexEditCore::compose(
        const TrimeshVertexEditDelta& accumulated,
        const TrimeshVertexEditDelta& movement) {
    if (accumulated.target != movement.target
            || accumulated.vertexIndex != movement.vertexIndex
            || accumulated.valueIndex != movement.valueIndex
            || accumulated.replicatedPoles != movement.replicatedPoles) {
        return std::nullopt;
    }

    TrimeshVertexEditDelta result;
    result.target = accumulated.target;
    result.vertexIndex = accumulated.vertexIndex;
    result.valueIndex = accumulated.valueIndex;
    result.replicatedPoles = accumulated.replicatedPoles;
    result.changes.reserve(accumulated.changes.size() + movement.changes.size());
    size_t accumulatedIndex {};
    size_t movementIndex {};
    while (accumulatedIndex < accumulated.changes.size()
            || movementIndex < movement.changes.size()) {
        if (movementIndex == movement.changes.size()
                || (accumulatedIndex < accumulated.changes.size()
                        && accumulated.changes[accumulatedIndex].ownerOrdinal
                                < movement.changes[movementIndex].ownerOrdinal)) {
            result.changes.push_back(accumulated.changes[accumulatedIndex++]);
            continue;
        }
        if (accumulatedIndex == accumulated.changes.size()
                || movement.changes[movementIndex].ownerOrdinal
                        < accumulated.changes[accumulatedIndex].ownerOrdinal) {
            result.changes.push_back(movement.changes[movementIndex++]);
            continue;
        }
        const auto& previous = accumulated.changes[accumulatedIndex++];
        const auto& next = movement.changes[movementIndex++];
        if (accumulated.target == TrimeshVertexEditTarget::VertexValue) {
            const auto scalar = VertexValueEdit::compose(
                    { accumulated.valueIndex, previous.before, previous.after },
                    { movement.valueIndex, next.before, next.after });
            if (!scalar.has_value()) {
                return std::nullopt;
            }
            if (scalar->changed()) {
                result.changes.push_back({ -1, scalar->before, scalar->after });
            }
        } else {
            if (previous.after != next.before) {
                return std::nullopt;
            }
            if (previous.before != next.after) {
                result.changes.push_back({ previous.ownerOrdinal, previous.before, next.after });
            }
        }
    }
    return result;
}

float TrimeshVertexEditCore::guideGain(
        const Mesh& mesh,
        int vertexIndex,
        const juce::String& parameterId) {
    const Vertex* vertex = vertexAt(mesh, vertexIndex);
    const int element = valueIndex(parameterId);
    return vertex != nullptr && element >= 0
            ? averageGuideGain(*vertex, element)
            : 0.5f;
}

int TrimeshVertexEditCore::valueIndex(const juce::String& parameterId) {
    const juce::String field = parameterId.fromLastOccurrenceOf(".", false, false);
    if (field == "time") {
        return Vertex::Time;
    }
    if (field == "red") {
        return Vertex::Red;
    }
    if (field == "blue") {
        return Vertex::Blue;
    }
    if (field == "phase") {
        return Vertex::Phase;
    }
    if (field == "amp") {
        return Vertex::Amp;
    }
    if (field == "curve") {
        return Vertex::Curve;
    }
    return -1;
}

}
