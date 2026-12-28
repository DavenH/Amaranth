#include "VertexValueBatch.h"

namespace {

using Direction = VertexValueBatch::Direction;

size_t writeIndex(size_t step, size_t size, Direction direction) {
    return direction == Direction::Forward ? step : size - step - 1;
}

bool applyWrite(const VertexValueBatch::ScalarWrite& write, Direction direction) {
    const auto delta = direction == Direction::Forward ? write.delta : write.delta.inverse();
    return write.vertex != nullptr && VertexValueEdit::apply(*write.vertex, delta);
}

void restorePrefix(const VertexValueBatch& packet, size_t applied, Direction direction) {
    const auto inverse = direction == Direction::Forward ? Direction::Inverse : Direction::Forward;
    for (size_t step = applied; step > 0; --step) {
        const size_t index = writeIndex(step - 1, packet.writes.size(), direction);
        const bool restored = applyWrite(packet.writes[index], inverse);
        jassert(restored);
    }
}

}

bool VertexValueBatch::apply(Direction direction) const {
    for (size_t step = 0; step < writes.size(); ++step) {
        const size_t index = writeIndex(step, writes.size(), direction);
        if (!applyWrite(writes[index], direction)) {
            restorePrefix(*this, step, direction);
            return false;
        }
    }

    return true;
}
