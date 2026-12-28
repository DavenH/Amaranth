#pragma once

#include <cstdint>
#include <optional>

class EnvRasterizer;
class SingletonRepo;

// Serialized control-thread transport. The host owns clocks, timers and toolkit
// publication; envelope simulation and audio notes use the existing services.
class CycleTransport final {
public:
    enum class Timer { Main, Release };
    static constexpr int timerIntervalMilliseconds = 10;

    class Host {
    public:
        virtual ~Host() = default;
        virtual int auditionKey() const = 0;
        virtual void updatePrimarySlider(float position) = 0;
        virtual void publishPosition() = 0;
        virtual void setPlayingState(bool playing) = 0;
        virtual void setTimer(Timer timer, bool running) = 0;
        virtual void startClock() = 0;
        virtual void initialTick() = 0;
        virtual void repaintEnvelope() = 0;
    };

    CycleTransport(SingletonRepo& repo, Host& host);

    float progress() const { return x; }
    double envelopePosition() const { return envPos; }
    bool isPlaying() const { return playing; }
    bool isTimerRunning(Timer timer) const { return activeTimer == timer; }

    void setProgress(float position, bool updateMorphPanel = true);
    void setXAndUpdate(float position);
    bool startPlayback();
    void stopPlayback();
    void resetPlayback(bool update);
    void togglePlayback();
    // Retire before a document/source or host disappears. No envelope lookup,
    // release simulation, progress reset or graphic publication occurs.
    void retire();
    void tick(Timer timer, float delta);
    void startAudio();
    void stopAudio();
    void setAudioPosition();
    float scratchPosition(int channel) const;

private:
    EnvRasterizer* currentEnvelope() const;
    bool selectPlaybackSource();
    bool setTimer(Timer timer, bool running, std::uint64_t operation);
    bool beginClock(std::uint64_t operation);
    bool start(std::uint64_t operation);
    bool stop(std::uint64_t operation);
    bool reset(bool update, std::uint64_t operation);
    void simulatePosition();
    void advanceEnvelope(float increment, Timer timer, std::uint64_t operation);

    SingletonRepo& repo;
    Host& host;
    std::uint64_t epoch {};
    std::optional<Timer> activeTimer;
    bool playing {};
    float x {};
    float incrementScale { 1.f };
    double envPos {};
    int midiKeyPlaying { 64 };
};
