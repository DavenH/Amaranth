#include "GraphicPreparationObservation.h"

namespace GraphicPreparationObservation {

std::int64_t elapsed(Anchor anchor) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - anchor).count();
}

Records::Records(Anchor anchor) : m_anchor(anchor) {
}

std::size_t Records::begin(Phase phase, const Facts& facts) {
    const std::lock_guard<std::mutex> lock(m_mutex);
    if (m_data.size == capacity) {
        ++m_data.dropped;
        return capacity;
    }
    const auto index = m_data.size++;
    m_data.rows[index] = { phase, facts, elapsed(m_anchor), -1, false };
    return index;
}

void Records::complete(std::size_t index) {
    if (index == capacity) {
        return;
    }
    const std::lock_guard<std::mutex> lock(m_mutex);
    auto& row = m_data.rows[index];
    row.endNanoseconds = elapsed(m_anchor);
    row.complete = true;
}

Snapshot Records::snapshot() const {
    const std::lock_guard<std::mutex> lock(m_mutex);
    auto result = m_data;
    for (std::size_t index = 0; index < result.size; ++index) {
        result.incomplete += !result.rows[index].complete;
    }
    return result;
}

Span::Span(const Handle& observation, Phase phase) : m_records(observation.records) {
    if (m_records) {
        m_index = m_records->begin(phase, observation.facts);
    }
}

Span::~Span() {
    if (m_records) {
        m_records->complete(m_index);
    }
}

void mark(const Handle& observation, Phase phase) {
    if (observation) {
        observation.records->complete(observation.records->begin(phase, observation.facts));
    }
}

}
