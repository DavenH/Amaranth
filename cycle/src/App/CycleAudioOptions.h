#pragma once

#include <array>

class Settings;
class SingletonRepo;

// Original preset audio options. Settings retains storage and serialization;
// callers retain their existing dirty publication and history policy.
class CycleAudioOptions final {
public:
    struct Facts {
        int declick;
        int pitchBendRange;
    };

    inline static constexpr std::array<int, 3> bendRanges { 2, 6, 12 };

    explicit CycleAudioOptions(SingletonRepo& repo);

    Facts facts() const;
    bool toggleDeclick();
    bool setPitchBendRange(int range);

private:
    Settings& settings;
};
