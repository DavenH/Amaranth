#pragma once

#include <cstdint>
#include <optional>

#include <App/Doc/Document.h>
#include <App/SingletonAccessor.h>

class AudioHub;
class SynthAudioSource;

// Serialized control-thread playback phases; resource recipes remain in
// CyclePresetPreparation and the original hosts retain their UI interleaving.
class CycleAudioPlayback final : public SingletonAccessor, private Document::Listener {
public:
    enum class Intent { PreserveSynth, SelectSynth };

    struct Result {
        bool running {};
        juce::String error;
    };

    struct LoadTicket {
        std::uint64_t serial {};
        std::uint64_t documentIdentity {};
        bool playSynth {};
    };

    explicit CycleAudioPlayback(SingletonRepo& repo);
    ~CycleAudioPlayback() override;

    Result startOutput();
    Result retryConfiguredOutput();
    void stopOutput();
    void shutdown();
    bool canReplacePreset() const;
    void requestPresetLoad(Intent intent);
    LoadTicket currentLoad() const { return load; }
    bool beginPostLoad(const LoadTicket& ticket);
    bool prepareEffects(const LoadTicket& ticket);
    bool prepareSamples(const LoadTicket& ticket);
    bool resumePrepared(const LoadTicket& ticket);

private:
    void documentAboutToLoad() override;
    void documentHasLoaded() override;
    bool isCurrent(const LoadTicket& ticket) const;
    void pause();
    void resetPhases();
    AudioHub& hub();
    const AudioHub& hub() const;
    SynthAudioSource& source();
    const SynthAudioSource& source() const;

    Document& document;
    LoadTicket load;
    Intent nextIntent { Intent::PreserveSynth };
    bool paused {};
    bool closed {};
    bool loadReady { true };
    bool began {};
    bool effectsPrepared {};
    bool samplesPrepared {};
    bool resumed {};
    std::optional<std::uint64_t> failedDeviceStart;
};
