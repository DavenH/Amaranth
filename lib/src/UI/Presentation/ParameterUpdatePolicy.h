#pragma once

namespace ParameterUpdatePolicy {

enum class Phase { Begin, Live, Finish };

// ParameterGroup's original graphical gesture gate. Toolkit callers retain
// reduce/refresh/restore dispatch; owners supply eligibility and realtime facts.
constexpr bool requestsGraphics(Phase phase, bool eligible, bool realtime) {
    return eligible && (phase == Phase::Finish || realtime);
}

}
