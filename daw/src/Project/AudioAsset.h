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
    static Ptr read(const juce::File& file);
    static void restore(Tree project);
    std::shared_ptr<const Samples> atRate(double hz);

    double rate = 0;
    std::shared_ptr<Samples> samples = std::make_shared<Samples>();
    const juce::Uuid id;

private:
    std::map<double, std::weak_ptr<const Samples>> converted;
};

void mixSamples(AudioAsset::Samples& output, int destination, const AudioAsset::Samples& input,
        int offset, int length, float gain);
double framesPerBeat(Tree clip, double tempo);
void setAudioWindow(Tree clip, double tempo, int offset, int frames, juce::UndoManager* undo);
juce::Result importAudio(Tree track, Tree clip, const juce::var& cmd, juce::UndoManager& undo);
juce::Result editAudio(Tree clip, const juce::var& cmd, juce::UndoManager& undo);

}
