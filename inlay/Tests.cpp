#include <iostream>
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

#include "Processor.h"

namespace {
using namespace juce;
using namespace Inlay;

void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void tone(File file, double frequency, bool pluck = false) {
    AudioBuffer<float> buffer(2, 44100);
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const double phase = MathConstants<double>::twoPi * frequency * i / 44100.;
        const double time = i / 44100.;
        const auto value = (float) (pluck ? .48 * std::exp(-3.4 * time) * (std::sin(phase)
                + .42 * std::sin(2.002 * phase) + .23 * std::sin(3.006 * phase) + .14 * std::sin(5.01 * phase))
                                         : .5 * std::sin(phase));
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value * .5f);
    }
    WavAudioFormat format;
    std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(file.createOutputStream().release(),
            44100, 2, 24, {}, 0));
    check(writer && writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples()), "write tone");
}

void verifyVoice(Processor& synth, int rate, bool cycles, int key) {
    synth.prepareToPlay(rate, 257);
    *synth.cycles = cycles;
    AudioBuffer<float> block(2, 257);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, key, 1.f), 13);
    int crossings = 0;
    int last = 0;
    float previous = 0;
    for (int start = 0; start < rate * 2 + 300; start += 257) {
        synth.processBlock(block, midi);
        for (int i = 0; i < 257; ++i) {
            const float value = block.getSample(0, i);
            check(std::abs(value * .5f - block.getSample(1, i)) < .00001f, "stereo phase");
            check(start + i >= 13 || value == 0.f, "MIDI offset");
            if (previous < 0 && value >= 0) {
                ++crossings;
            }
            previous = value;
            if (std::abs(value) > .0001f) {
                last = start + i;
            }
        }
    }
    const double ratio = std::exp2((key - 69.) / 12.);
    const double duration = cycles ? 1. : 1. / ratio;
    std::cout << rate << " Hz, key " << key << ", cycles " << cycles << ", crossings " << crossings
            << ", last frame " << last << std::endl;
    check(std::abs(last - rate * duration - 13) < 160, "duration");
    check(std::abs(crossings - 440 * ratio * duration) < 5, "frequency");
}

void verifyMap(const File& dir, const File& a, Instrument map) {
    std::atomic<bool> cancel {};
    Import clip;
    clip.load({ a.getFullPathName() }, map, cancel, { 100, 4510 });
    String error;
    auto restored = Instrument::restore(clip.result.save(), error);
    const auto* zone = restored.find(69, 127);
    check(zone && zone->start == 100 && zone->end == 4510 && zone->low == 60, "trim and split recall");
    const auto extra = dir.getChildFile("A6.wav");
    tone(extra, 1760);
    Import addition;
    addition.load({ extra.getFullPathName() }, restored, cancel);
    check(addition.result.find(60, 127)->low == 60 && addition.result.zones.size() == 4, "preserve manual split");
    auto layer = map.zones[1];
    layer.velocity = 40;
    map.zones.push_back(layer);
    map.map();
    check(map.find(69, 40)->velocity == 40 && map.find(69, 41)->velocity == 127, "velocity crossover");
    for (int n = 0; n < 128; ++n) {
        auto* z = map.find(n, 100);
        check(z && z->low <= n && z->high >= n, "coverage");
    }
    cancel = true;
    Import stopped;
    stopped.load({ dir.getFullPathName() }, {}, cancel);
    check(stopped.result.zones.empty(), "cancelled scan");
    const auto missing = dir.getChildFile("missing.wav");
    auto seed = restored.save();
    seed.getChild(1).setProperty("file", missing.getFullPathName(), nullptr);
    const auto lost = Instrument::restore(seed, error);
    check(error.isNotEmpty() && lost.find(69, 100)->sample->audio.getNumSamples() == 0, "missing sample");
    cancel = false;
    Import relink;
    relink.load({ a.getFullPathName() }, lost, cancel, {}, 1);
    const auto* linked = relink.result.find(69, 100);
    check(linked && linked->sample->audio.getNumSamples() && linked->start == 100 && linked->low == 60, "relink");
}

Instrument chromatic(const File& dir) {
    const auto set = dir.getChildFile("Concert grand");
    check(set.createDirectory().wasOk(), "samples directory");
    for (int note = 36; note < 96; ++note) {
        tone(set.getChildFile("Key_" + MidiMessage::getMidiNoteName(note, true, true, 3) + ".wav"),
                MidiMessage::getMidiNoteInHertz(note), true);
    }
    std::atomic<bool> cancel {};
    Import notes;
    notes.load({ set.getFullPathName() }, {}, cancel);
    check(notes.result.zones.size() == 60, "chromatic folder");
    for (int n = 36; n < 96; ++n) {
        auto* z = notes.result.find(n, 100);
        if (!z || z->root != n || z->sample->file.getFileNameWithoutExtension()
                != "Key_" + MidiMessage::getMidiNoteName(n, true, true, 3)) {
            std::cerr << "Failed key " << n << std::endl;
            for (auto& key : notes.result.zones) {
                if (key.review) {
                    std::cerr << key.sample->file.getFileName() << " " << key.sample->pitch << std::endl;
                }
            }
            check(false, "chromatic detection");
        }
    }
    return notes.result;
}

#if JUCE_MAC
void verifyDrop(const File& file) {
    Processor synth;
    synth.prepareToPlay(44100, 256);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    auto* target = dynamic_cast<FileDragAndDropTarget*>(editor.get());
    const StringArray paths { file.getFullPathName() };
    String error;
    int version = 0;
    for (bool apply : { false, true }) {
        check(target && target->isInterestedInFileDrag(paths), "available drop target");
        target->filesDropped(paths, 0, 0);
        const auto deadline = Time::getMillisecondCounterHiRes() + 5000.;
        AudioBuffer<float> audio(2, 256);
        MidiBuffer midi;
        do {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .02, false);
            check(synth.snapshot(error, version).zones.empty(), "import preview is temporary");
            midi.addEvent(MidiMessage::noteOn(1, 69, 1.f), 0);
            synth.processBlock(audio, midi);
        } while (audio.getMagnitude(0, 256) == 0.f && Time::getMillisecondCounterHiRes() < deadline);
        check(audio.getMagnitude(0, 256) > 0.f, "play staged sample");
        const bool handled = editor->keyPressed(KeyPress(apply ? KeyPress::returnKey : KeyPress::escapeKey));
        check(handled && synth.snapshot(error, version).zones.size() == (apply ? 1 : 0), "cancel or apply preview");
        if (!apply) {
            synth.processBlock(audio, midi);
            check(audio.getMagnitude(0, 256) == 0.f, "cancel stops preview");
        }
    }
}
#endif

void run(int argc, char** argv) {
    const auto dir = File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("InlayTest", "", false);
    const ScopeGuard remove { [&] { dir.deleteRecursively(); } };
    check(dir.createDirectory().wasOk(), "fixture directory");
    const auto a = dir.getChildFile("unnamed.wav");
    tone(a, 440);
  #if JUCE_MAC
    verifyDrop(a);
  #endif
    std::atomic<bool> cancel {};
    Import single;
    single.load({ a.getFullPathName() }, {}, cancel);
    check(single.error.isEmpty() && single.result.zones.size() == 1, "import");
    auto& zone = single.result.zones.front();
    std::cout << "Detected " << zone.sample->pitch << std::endl;
    check(zone.root == 69 && std::abs(zone.tune) < 5, "pitch tracking");
    Processor synth;
    synth.publish(single.result);
    MemoryBlock state;
    synth.getStateInformation(state);
    synth.publish({});
    synth.setStateInformation(state.getData(), (int) state.getSize());
    for (int rate : { 44100, 48000 }) {
        for (int key : { 57, 81 }) {
            verifyVoice(synth, rate, true, key);
            verifyVoice(synth, rate, false, key);
        }
    }
    tone(dir.getChildFile("A2.wav"), 220);
    tone(dir.getChildFile("A5.wav"), 880);
    Import folder;
    folder.load({ dir.getFullPathName() }, single.result, cancel);
    auto& map = folder.result;
    check(map.zones.size() == 3 && map.find(63, 100)->root == 57 && map.find(64, 100)->root == 69, "midpoint");
    map.split(1, 60);
    check(map.find(59, 100)->root == 57 && map.find(60, 100)->root == 69, "manual split");
    verifyMap(dir, a, map);
    auto dense = chromatic(dir);
    if (argc > 1) {
        const auto set = dir.getChildFile("Glass bells");
        check(set.createDirectory().wasOk(), "samples directory");
        for (int note = 38; note < 96; note += 6) {
            tone(set.getChildFile("Glass_" + MidiMessage::getMidiNoteName(note, true, true, 3) + ".wav"),
                    MidiMessage::getMidiNoteInHertz(note), true);
        }
        Import bells;
        bells.load({ set.getFullPathName() }, {}, cancel);
        check(bells.result.zones.size() == 10, "folder");
        for (int i = 0; i < 10; ++i) {
            check(bells.result.zones[i].root == 38 + 6 * i, "sparse notes");
        }
        synth.publish(bells.result);
        *synth.cycles = true;
        std::unique_ptr<AudioProcessorEditor> fold(synth.createEditor());
        Processor keys;
        keys.light = true;
        keys.publish(dense);
        std::unique_ptr<AudioProcessorEditor> mesa(keys.createEditor());
        bool done = false;
        bool success = true;
        Timer::callAfterDelay(800, [&] {
            for (auto* editor : { fold.get(), mesa.get() }) {
                const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
                const auto file = File(argv[1]).getChildFile(editor == fold.get() ? "fold.png" : "mesa.png");
                file.deleteFile();
                FileOutputStream stream(file);
                success &= PNGImageFormat().writeImageToStream(image, stream);
            }
            done = true;
          #if !JUCE_MAC
            MessageManager::getInstance()->stopDispatchLoop();
          #endif
        });
      #if JUCE_MAC
        while (!done) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .05, false);
        }
      #else
        MessageManager::getInstance()->runDispatchLoop();
      #endif
        check(success, "capture");
    }
}
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    try {
        run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << error.what() << std::endl;
        return 1;
    }
    return 0;
}
