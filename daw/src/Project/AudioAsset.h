#pragma once

#include "Project/Project.h"

namespace Daw {

inline bool isAudioClip(Tree clip) { return clip.hasType("clip") && clip.hasProperty("audioPath"); }

class AudioAsset final : public juce::ReferenceCountedObject {
public:
    using Ptr = juce::ReferenceCountedObjectPtr<AudioAsset>;
    using Samples = juce::AudioBuffer<float>;

    static constexpr auto extensions = "*.wav;*.aif;*.aiff"
      #if JUCE_USE_OGGVORBIS
            ";*.ogg"
      #endif
      #if JUCE_USE_FLAC
            ";*.flac"
      #endif
            ;
    static bool accepts(const juce::File& file);
    static juce::String formatName(const juce::File& file);
    static Ptr from(Tree clip);
    static Ptr inProject(Tree project, const juce::File& file);

    struct Budget {
        explicit Budget(juce::int64 bytes) : remaining(bytes) {}
        std::atomic<juce::int64> remaining;
    };

    static constexpr auto memoryError = "Decoded audio limit reached. Close the preview or use a shorter recording.";
    static Ptr generated(int frames, double rate);
    static Ptr read(const juce::File& file, juce::String* failure = nullptr, std::shared_ptr<Budget> budget = {});
    static juce::Result restore(Tree project);

    struct Source {
        juce::File path;
        juce::Time modified;
        juce::int64 bytes = 0;
        bool matches(const juce::File& file) const;
    };

    const Source& source() const { return original; }
    bool matches(const juce::File& file) const { return original.matches(file); }
    std::shared_ptr<const Samples> atRate(double hz);

    double rate = 0;
    std::shared_ptr<Samples> samples;
    const juce::Uuid id;

private:
    std::shared_ptr<Samples> allocate(int channels, int frames) const;
    std::shared_ptr<Budget> budget;
    Source original;
    juce::CriticalSection cacheLock;
    std::map<double, std::weak_ptr<const Samples>> converted;
};

void mixSamples(AudioAsset::Samples& output, int destination, const AudioAsset::Samples& input,
        int offset, int length, float gain);
double framesPerBeat(Tree clip, double tempo);
void setAudioWindow(Tree clip, double tempo, int offset, int frames, juce::UndoManager* undo);
juce::Result assignSample(Tree track, const juce::var& cmd, juce::UndoManager& undo);
juce::Result importAudio(Tree track, Tree clip, const juce::var& cmd, juce::UndoManager& undo);
juce::Result editAudio(Tree clip, const juce::var& cmd, juce::UndoManager& undo);

}
