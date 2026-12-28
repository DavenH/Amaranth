#include "VertexPropertyEditing.h"

#include "PanelState.h"
#include "../Curve/Mesh/CollisionDetector.h"

namespace {

using Direction = VertexPropertyEditing::Direction;
using WritePacket = VertexPropertyEditing::WritePacket;

bool applyOffsets(
        int dimension,
        double offset,
        const VertexPropertyEditing::Context& context,
        WritePacket& packet,
        std::uint32_t& changedFields) {
    packet.writes.reserve(context.targets.size());
    jassert(context.targets.size() < 10000);

    for (const auto& frame : context.targets) {
        const auto delta = VertexValueEdit::prepareOffset(*frame.vert, dimension, offset, context.limits);
        if (!delta.has_value() || !VertexValueEdit::apply(*frame.vert, *delta)) {
            return false;
        }
        packet.writes.push_back({ frame.vert, *delta });
        if (delta->changed()) {
            changedFields |= std::uint32_t(1) << dimension;
        }
    }

    return true;
}

void reject(VertexPropertyEditing::Result& result, VertexPropertyEditing::Status status) {
    const bool restored = result.packet.apply(Direction::Inverse);
    jassert(restored);
    result.packet.writes.clear();
    result.status = status;
}

}

VertexPropertyEditing::SelectionSummary VertexPropertyEditing::summarize(
        const std::vector<Vertex*>& selected,
        const Applicability& applicable,
        bool wrapsPhase) {
    SelectionSummary summary;
    summary.applicable = applicable;
    if (selected.empty()) {
        // Original empty-selection display resets do not reset relative edit baselines.
        return summary;
    }

    previousValues.fill(0);
    const float inverseSize = 1 / float(selected.size());
    for (const auto* vertex : selected) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            float value = vertex->values[dimension];
            if (dimension == Vertex::Phase && wrapsPhase && value > 1) {
                value -= 1;
            }
            previousValues[dimension] += value * inverseSize;
        }
    }

    summary.values = previousValues;
    summary.firstVertex = selected.front();
    summary.empty = false;
    return summary;
}

VertexPropertyEditing::Result VertexPropertyEditing::setValue(int dimension, double value, const Context& context) {
    Result result;
    result.controlValue = value;
    if (dimension < 0 || dimension >= Vertex::numElements || !context.applicable) {
        return result;
    }

    result.controlValue = previousValues[dimension];
    const double offset = value - previousValues[dimension];
    std::uint32_t changedFields = 0;
    if (!applyOffsets(dimension, offset, context, result.packet, changedFields)) {
        reject(result, Status::InvalidValue);
        return result;
    }

    context.collision.setCurrentSelection(context.mesh, context.targets);
    if (!context.collision.validate()) {
        reject(result, Status::Collision);
        return result;
    }

    previousValues[dimension] = (float) value;
    result.status = Status::Accepted;
    result.controlValue = value;
    result.changedFields = changedFields;
    result.refreshSelectedCube = dimension == Vertex::Time || dimension == Vertex::Red || dimension == Vertex::Blue;
    return result;
}

VertexPropertyEditing::Effects VertexPropertyEditing::phaseEffects(Phase phase, bool realtime, Status valueStatus) {
    Effects result;
    switch (phase) {
        case Phase::Down:
            result.reduceDetail = realtime;
            break;
        case Phase::Value:
            result.refresh = valueStatus == Status::Accepted && realtime;
            result.prepare = result.refresh;
            result.completeValue = valueStatus == Status::Accepted || valueStatus == Status::Collision;
            break;
        case Phase::End:
            result.restoreDetail = true;
            result.prepare = true;
            break;
    }
    return result;
}

VertexPropertyEditing::CubeFeedback VertexPropertyEditing::selectedCube(
        const std::vector<Vertex*>& selected,
        const std::set<VertCube*>& lines) {
    if (selected.size() == 1 && lines.size() == 1) {
        return { selected.front(), *lines.begin() };
    }

    return {};
}
