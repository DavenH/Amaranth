#include <App/AppConstants.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/AudioSourceRepo.h>
#include <Audio/Multisample.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Inter/MorphPositioner.h>

#include "CycleTransport.h"
#include "EnvelopeGraphicSource.h"
#include "../Audio/SynthAudioSource.h"
#include "../Audio/WavAudioSource.h"
#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../UI/VisualDsp.h"
#include "../Util/CycleEnums.h"

CycleTransport::CycleTransport(SingletonRepo& repo, Host& host) :
        repo (repo)
    ,   host (host) {}

EnvRasterizer* CycleTransport::currentEnvelope() const {
    EnvelopeGraphicSource source(repo);
    return source.envelopeRasterizer(source.currentGroup());
}

bool CycleTransport::setTimer(Timer timer, bool running, std::uint64_t operation) {
    if (running) {
        if (activeTimer && activeTimer != timer) {
            const auto previous = *activeTimer;
            activeTimer.reset();
            host.setTimer(previous, false);
            if (epoch != operation) {
                return false;
            }
        }
        activeTimer = timer;
    } else if (activeTimer == timer) {
        activeTimer.reset();
    }
    host.setTimer(timer, running);
    return epoch == operation;
}

void CycleTransport::simulatePosition() {
    auto* envelope = currentEnvelope();
    if (envelope == nullptr) {
        return;
    }
    const int group = repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::CurrentEnvGroup);
    auto* props = repo.get<MeshLibrary>("MeshLibrary").getCurrentEnvProps(group);
    if (props == nullptr) {
        jassertfalse;
        return;
    }
    if (!props->active) {
        return;
    }
    const auto snapshot = envelope->snapshotView();
    const bool canSimulate = envelope->canRasterizeWaveform();
    jassert(!canSimulate || !snapshot.intercepts().empty());
    if (canSimulate && !snapshot.intercepts().empty()) {
        envelope->simulateStart(envPos);
        envelope->simulateRender(x, envPos, *props, 1.f);
    }
}

void CycleTransport::setProgress(float position, bool updateMorphPanel) {
    const auto operation = ++epoch;
    if (updateMorphPanel) {
        host.updatePrimarySlider(position);
        if (epoch != operation) {
            return;
        }
    }
    x = juce::jlimit(0.f, 1.f, position);
    simulatePosition();
    setAudioPosition();
    if (epoch == operation) {
        host.publishPosition();
    }
}

void CycleTransport::setXAndUpdate(float position) {
    ++epoch;
    x = juce::jlimit(0.f, 1.f, position);
    host.publishPosition();
}

bool CycleTransport::startPlayback() {
    return start(++epoch);
}

bool CycleTransport::selectPlaybackSource() {
    auto& settings = repo.get<Settings>("Settings");
    const bool drawWave = settings.getGlobalSettingValue(AppSettings::DrawWave) != 0;
    if (drawWave) {
        const bool canStart = settings.getGlobalSettingValue(AppSettings::WaveLoaded) == 1;
        incrementScale = 1.f / repo.get<Multisample>("Multisample").getGreatestLengthSeconds();
        return canStart;
    }
    incrementScale = 1.f / repo.get<SynthAudioSource>("SynthAudioSource").getVoiceLengthSeconds();
    return repo.get<TimeRasterizer>("TimeRasterizer").canRasterizeWaveform()
            || repo.get<SpectRasterizer>("SpectRasterizer").canRasterizeWaveform();
}

bool CycleTransport::beginClock(std::uint64_t operation) {
    host.startClock();
    if (epoch != operation || !setTimer(Timer::Main, true, operation)) {
        return false;
    }
    host.initialTick();
    return epoch == operation;
}

bool CycleTransport::start(std::uint64_t operation) {
    const bool canStart = selectPlaybackSource();
    if (x >= 1.f) {
        x = 0.f;
    }
    if (auto* envelope = currentEnvelope()) {
        envelope->simulateStart(envPos);
    }
    playing = canStart;
    if (!canStart) {
        return false;
    }
    startAudio();
    if (epoch != operation || !setTimer(Timer::Release, false, operation) || !beginClock(operation)) {
        return false;
    }
    host.setPlayingState(true);
    return epoch == operation;
}

void CycleTransport::stopPlayback() {
    stop(++epoch);
}

bool CycleTransport::stop(std::uint64_t operation) {
    if (!setTimer(Timer::Main, false, operation)) {
        return false;
    }
    if (playing) {
        if (auto* envelope = currentEnvelope()) {
            if (envelope->simulateStop(envPos)) {
                if (!setTimer(Timer::Release, true, operation)) {
                    return false;
                }
            }
        }
    }
    stopAudio();
    if (epoch != operation) {
        return false;
    }
    playing = false;
    host.setPlayingState(false);
    return epoch == operation;
}

void CycleTransport::resetPlayback(bool update) {
    reset(update, ++epoch);
}

bool CycleTransport::reset(bool update, std::uint64_t operation) {
    if (!stop(operation)) {
        return false;
    }
    x = 0.f;
    if (repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawWave) != 0) {
        WavAudioSource* source = repo.get<AudioSourceRepo>("AudioSourceRepo").getWavAudioSource();
        if (source != nullptr) {
            source->positionChanged();
        }
    }
    if (epoch == operation && update) {
        host.publishPosition();
    }
    return epoch == operation;
}

void CycleTransport::togglePlayback() {
    const auto operation = ++epoch;
    if (playing) {
        if (stop(operation)) {
            reset(true, operation);
        }
    } else {
        if (setTimer(Timer::Release, false, operation) && reset(x > 0.999f, operation)) {
            start(operation);
        }
    }
}

void CycleTransport::retire() {
    const auto operation = ++epoch;
    if (!setTimer(Timer::Main, false, operation) || !setTimer(Timer::Release, false, operation)) {
        return;
    }
    stopAudio();
    if (epoch != operation) {
        return;
    }
    playing = false;
    host.setPlayingState(false);
}

void CycleTransport::startAudio() {
    if (x >= 1.f) {
        return;
    }
    const auto operation = epoch;
    const int key = host.auditionKey();
    if (epoch != operation) {
        return;
    }
    midiKeyPlaying = juce::jlimit<int>(Constants::LowestMidiNote, Constants::HighestMidiNote, key);
    float velocity = 0.8f;
    if (repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawWave) != 0) {
        velocity = 1.f - repo.getMorphPosition().getValue(Vertex::Blue);
    }
    repo.get<AudioHub>("AudioHub").getKeyboardState().noteOn(1, midiKeyPlaying, juce::jmax(0.01f, velocity));
}

void CycleTransport::stopAudio() {
    if (playing) {
        repo.get<AudioHub>("AudioHub").getKeyboardState().noteOff(1, midiKeyPlaying, 0.8f);
    }
}

void CycleTransport::setAudioPosition() {
    if (playing && repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawWave) != 0) {
        repo.get<AudioSourceRepo>("AudioSourceRepo").getWavAudioSource()->positionChanged();
    }
}

void CycleTransport::tick(Timer timer, float delta) {
    if (activeTimer != timer) {
        return;
    }
    const auto operation = epoch;
    const float increment = incrementScale * delta;
    if (timer == Timer::Main) {
        x = juce::jmin(1.f, x + increment);
        if (x == 1.f) {
            if (!stop(operation)) {
                return;
            }
        } else {
            host.publishPosition();
        }
    }
    if (epoch == operation) {
        advanceEnvelope(increment, timer, operation);
    }
}

void CycleTransport::advanceEnvelope(float increment, Timer timer, std::uint64_t operation) {
    auto* envelope = currentEnvelope();
    if (envelope == nullptr) {
        setTimer(Timer::Release, false, operation);
        return;
    }
    const int group = repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::CurrentEnvGroup);
    auto* props = repo.get<MeshLibrary>("MeshLibrary").getCurrentEnvProps(group);
    if (props == nullptr) {
        jassertfalse;
        setTimer(Timer::Release, false, operation);
        return;
    }
    bool alive = props->active;
    if (alive) {
        const auto snapshot = envelope->snapshotView();
        const bool canSimulate = envelope->canRasterizeWaveform();
        jassert(!canSimulate || !snapshot.intercepts().empty());
        if (canSimulate && snapshot.intercepts().empty()) {
            setTimer(Timer::Release, false, operation);
            return;
        }
        alive = canSimulate && !snapshot.intercepts().empty()
                && envelope->simulateRender(increment, envPos, *props, 1.f);
    }
    if (!alive) {
        if (!setTimer(Timer::Release, false, operation)) {
            return;
        }
    }
    if (timer == Timer::Release) {
        host.repaintEnvelope();
    }
}

float CycleTransport::scratchPosition(int channel) const {
    const int axis = repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::CurrentMorphAxis);
    return axis == Vertex::Time ? repo.get<VisualDsp>("VisualDsp").getScratchPosition(channel) : x;
}
