#include <algorithm>
#include <cmath>

#include "VertexGuideEditing.h"
#include "VertexPropertySpec.h"
#include "../Curve/Mesh/Mesh.h"
#include "../Curve/Mesh/VertCube.h"

namespace {

using Direction = VertexValueBatch::Direction;
using Packet = VertexGuideEditing::AssignmentPacket;

bool applyStep(const VertexGuideEditing::AssignmentStep& step, int dimension, Direction direction) {
    const int expected = direction == Direction::Forward ? step.before : step.after;
    if (step.cube == nullptr || step.cube->guideCurveAt(dimension) != expected) {
        return false;
    }
    if (direction == Direction::Forward) {
        step.cube->guideCurveAt(dimension) = static_cast<char>(step.after);
        if (!step.sharpness.apply(direction)) {
            step.cube->guideCurveAt(dimension) = static_cast<char>(step.before);
            return false;
        }
    } else {
        if (!step.sharpness.apply(direction)) {
            return false;
        }
        step.cube->guideCurveAt(dimension) = static_cast<char>(step.before);
    }
    return true;
}

std::size_t stepIndex(std::size_t step, std::size_t count, Direction direction) {
    return direction == Direction::Forward ? step : count - step - 1;
}

void restorePrefix(const Packet& packet, std::size_t applied, Direction direction) {
    const auto inverse = direction == Direction::Forward ? Direction::Inverse : Direction::Forward;
    for (std::size_t step = applied; step > 0; --step) {
        const auto index = stepIndex(step - 1, packet.steps.size(), direction);
        const bool restored = applyStep(packet.steps[index], packet.dimension, inverse);
        jassert(restored);
    }
}

void initializeSharpness(VertexGuideEditing::AssignmentStep& step) {
    bool adjust = true;
    for (const auto* vertex : step.cube->lineVerts) {
        if (vertex->values[Vertex::Curve] > 0.01f) {
            adjust = false;
        }
    }
    if (adjust) {
        for (auto* vertex : step.cube->lineVerts) {
            const float before = vertex->values[Vertex::Curve];
            vertex->setMaxSharpness();
            step.sharpness.writes.push_back({ vertex, { Vertex::Curve, before, vertex->values[Vertex::Curve] } });
        }
    }
}

}

VertexGuideEditing::VertexGuideEditing() {
    previousGains.fill(0.5f);
}

VertexGuideEditing::Summary VertexGuideEditing::summarize(
        const std::vector<Vertex*>& logical, const std::optional<Gains>& closestGains, bool hiddenDimensions) {
    Summary result;
    if (logical.empty() || hiddenDimensions) {
        result.channels = VertexPropertySpec::inspectSelection(logical, hiddenDimensions, 0).guideChannels;
    }
    result.gains.fill(0.5f);
    if (!logical.empty()) {
        previousGains.fill(0.f);
        if (closestGains) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                previousGains[dimension] += (*closestGains)[dimension];
            }
        }
        result.gains = previousGains;
    }
    return result;
}

VertexGuideEditing::GainResult VertexGuideEditing::gainEvent(
        Phase phase, int dimension, double value, const GainContext& context) {
    GainResult result;
    if (!juce::isPositiveAndBelow(dimension, Vertex::numElements)
            || !std::isfinite(value) || value < 0 || value > 1) {
        return result;
    }
    result.accepted = true;
    result.enabled = context.applicable && !context.guideIsNull;
    if (result.enabled && phase == Phase::Value) {
        for (auto* cube : context.firstOwners) {
            ++result.ownerVisits;
            if (cube != nullptr) {
                float& unit = cube->guideCurveGainAt(dimension);
                const float after = juce::jlimit<float>(0.f, 1.f, unit + (value - previousGains[dimension]));
                result.writes += unit != after;
                unit = after;
            }
        }
        result.changed = result.writes != 0;
    }
    previousGains[dimension] = static_cast<float>(value);
    if (result.enabled) {
        result.effects = { phase == Phase::Down, phase == Phase::Value, phase == Phase::End };
    }
    return result;
}

VertexGuideEditing::Gains VertexGuideEditing::gains(const VertCube& cube) {
    Gains result;
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        result[static_cast<std::size_t>(dimension)] = cube.guideCurveGainAt(dimension);
    }
    return result;
}

std::vector<VertCube*> VertexGuideEditing::firstOwners(const std::vector<Vertex*>& logical) {
    std::vector<VertCube*> result;
    result.reserve(logical.size());
    for (auto* vertex : logical) {
        result.push_back(vertex->owners.isEmpty() ? nullptr : vertex->owners.getFirst());
    }
    return result;
}

std::vector<VertexGuideEditing::Mapping> VertexGuideEditing::captureMappings(
        const std::vector<Vertex*>& logical, int dimension) {
    std::vector<Mapping> result;
    for (auto* vertex : logical) {
        for (auto* cube : vertex->owners) {
            result.push_back({ cube, cube->guideCurveAt(dimension) });
        }
    }
    return result;
}

std::vector<VertexGuideEditing::Mapping> VertexGuideEditing::captureMappings(
        const std::vector<VertCube*>& owners, int dimension) {
    std::vector<Mapping> result;
    result.reserve(owners.size());
    for (auto* cube : owners) {
        result.push_back({ cube, cube != nullptr ? cube->guideCurveAt(dimension) : -1 });
    }
    return result;
}

std::optional<VertexGuideEditing::AssignmentPacket> VertexGuideEditing::assign(
        Mesh& mesh, const std::vector<Mapping>& owners, int channel, int dimension) {
    if (!juce::isPositiveAndBelow(dimension, Vertex::numElements)) {
        return std::nullopt;
    }
    AssignmentPacket result;
    result.dimension = dimension;
    for (const auto& owner : owners) {
        if (owner.cube == nullptr || std::find(mesh.getCubes().begin(), mesh.getCubes().end(), owner.cube)
                == mesh.getCubes().end()) {
            continue;
        }
        const int before = owner.cube->guideCurveAt(dimension);
        owner.cube->guideCurveAt(dimension) = static_cast<char>(channel);
        result.steps.push_back({ owner.cube, before, owner.cube->guideCurveAt(dimension), {} });
        if (dimension == Vertex::Time) {
            initializeSharpness(result.steps.back());
        }
    }
    return result;
}

void VertexGuideEditing::restoreMappings(Mesh& mesh, const std::vector<Mapping>& before, int dimension) {
    for (const auto& mapping : before) {
        if (mapping.cube != nullptr && std::find(mesh.getCubes().begin(), mesh.getCubes().end(), mapping.cube)
                != mesh.getCubes().end()) {
            mapping.cube->guideCurveAt(dimension) = static_cast<char>(mapping.channel);
        }
    }
}

bool VertexGuideEditing::AssignmentPacket::changed() const {
    for (const auto& step : steps) {
        if (step.before != step.after || std::any_of(step.sharpness.writes.begin(), step.sharpness.writes.end(),
                [](const auto& write) { return write.delta.changed(); })) {
            return true;
        }
    }
    return false;
}

bool VertexGuideEditing::AssignmentPacket::apply(Direction direction) const {
    if (!juce::isPositiveAndBelow(dimension, Vertex::numElements)) {
        return false;
    }
    for (std::size_t step = 0; step < steps.size(); ++step) {
        const auto index = stepIndex(step, steps.size(), direction);
        if (!applyStep(steps[index], dimension, direction)) {
            restorePrefix(*this, step, direction);
            return false;
        }
    }
    return true;
}
