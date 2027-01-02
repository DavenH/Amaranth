#include <iostream>
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

#include "Processor.h"
#include "Patch.h"
#include "EnvelopeEditor.h"
#include "Waveform.h"
#include "UI/Properties/PropertySegmentedSelector.h"
#include "UI/Properties/RotaryDial.h"
#include "UI/ToolbarIcons.h"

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

void verifyDownsampling(const File& dir) {
    const auto file = dir.getChildFile("alias.wav");
    const ScopeGuard remove { [&] { file.deleteFile(); } };
    tone(file, 15000.);
    std::atomic<bool> cancel {};
    Import source;
    source.load({ file.getFullPathName() }, {}, cancel);
    source.result.zones.front().root = 60;
    source.result.zones.front().tune = 0;
    Processor synth;
    synth.prepareToPlay(44100, 4096);
    synth.publish(source.result);
    *synth.cycles = false;
    AudioBuffer<float> output(2, 4096);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, 60, 1.f), 0);
    synth.processBlock(output, midi);
    check(output.getMagnitude(1024, 3072) > .15f, "pass high frequencies at unity");
    synth.prepareToPlay(44100, 4096);
    midi.addEvent(MidiMessage::noteOn(1, 72, 1.f), 0);
    synth.processBlock(output, midi);
    check(output.getMagnitude(1024, 3072) < .0001f, "reject folded harmonics when pitching up");
}

void verifyStorage(const Instrument& single) {
    const auto& toneFile = single.zones.front().sample->file;
    const auto file = toneFile.getSiblingFile("padding.wav");
    const ScopeGuard remove { [&] { file.deleteFile(); } };
    // Four zones of exactly 64 MiB each after decoding 16-bit stereo.
    WavAudioFormat format;
    std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(file.createOutputStream().release(),
            44100, 2, 16, {}, 0));
    AudioBuffer<float> silence(2, 65536);
    silence.clear();
    for (int i = 0; i < 128; ++i) {
        check(writer && writer->writeFromAudioSampleBuffer(silence, 0, silence.getNumSamples()), "write long fixture");
    }
    writer.reset();
    ValueTree state("Inlay");
    for (int root : { 50, 60, 69, 80 }) {
        state.appendChild(ValueTree("Zone", { { "file", file.getFullPathName() }, { "root", root },
                { "low", root }, { "high", root }, { "velocity", 127 }, { "end", 8388608 } }), nullptr);
    }
    String error;
    auto map = Instrument::restore(state, error);
    check(error.isEmpty() && map.zones.size() == 4 && !map.zones.front().sample->streamed(), "256 MiB stays resident");
    map = {};
    auto extra = single.save().getChild(0);
    extra.setProperty("root", 90, nullptr);
    extra.setProperty("start", 9000, nullptr);
    state.appendChild(extra.createCopy(), nullptr);
    map = Instrument::restore(state, error);
    check(error.isEmpty() && map.zones.size() == 5, "restore large map");
    for (const auto& zone : map.zones) {
        check(zone.sample->streamed() && zone.sample->attackStart() == zone.start
                && zone.sample->audio.getNumSamples() < 12000, "cache prefix and trimmed attacks");
    }
    Import smaller;
    std::atomic<bool> cancel {};
    smaller.load({ toneFile.getFullPathName() }, map, cancel);
    check(smaller.error.isEmpty() && smaller.action == Import::Action::Replace, "replace long sample");
    for (const auto& zone : smaller.result.zones) {
        check(!zone.sample->streamed() && zone.sample->frames == zone.end, "recover resident samples");
    }
}

void verifyMonoPlayback(Instrument instrument) {
    constexpr int blockSize = 1031;
    constexpr int offset = 17;
    auto& zone = instrument.zones.front();
    zone.tune = 0;
    zone.start = 73;
    zone.end = 2039;
    Processor stereo, mono;
    stereo.publish(instrument);
    auto sample = std::make_shared<Sample>(*zone.sample);
    sample->audio.setSize(1, sample->frames, true);
    zone.sample = sample;
    mono.publish(instrument);
    for (auto* synth : { &stereo, &mono }) {
        synth->prepareToPlay(44100, blockSize);
    }
    AudioBuffer<float> reference(2, blockSize), actual(2, blockSize);
    MidiBuffer notes;
    for (int key : { 69, 62, 76 }) {
        notes.addEvent(MidiMessage::noteOn(1, key, .5f), offset);
    }
    for (int block = 0; block < 2; ++block) {
        auto events = notes;
        stereo.processBlock(reference, events);
        mono.processBlock(actual, notes);
        check(reference.getMagnitude(0, blockSize) > .01f, "audible trimmed chord");
        for (int ch = 0; ch < 2; ++ch) {
            actual.addFrom(ch, 0, reference, 0, 0, blockSize, -1.f);
        }
        check(actual.getMagnitude(0, blockSize) < 1.e-6f, "mono chord matches left input on both outputs");
    }
    const int end = offset + zone.end - zone.start - blockSize;
    check(reference.getMagnitude(end, blockSize - end) == 0.f, "trim stops inside the block");
}

void comparePlayback(Instrument resident, bool cycles, int rate) {
    resident.zones.front().start = 9000;
    resident.zones.front().tune = 0;
    Instrument streamed = resident;
    auto& zone = streamed.zones.front();
    zone.sample = zone.sample->withAttack(zone.start);
    check(zone.sample && zone.sample->streamed() && zone.sample->previewMono().getNumSamples() == zone.end,
            "full waveform on demand");
    Processor ram, disk;
    ram.publish(resident);
    disk.publish(streamed);
    for (auto* synth : { &ram, &disk }) {
        synth->prepareToPlay(rate, 257);
        *synth->cycles = cycles;
        synth->setNonRealtime(true);
    }
    AudioBuffer<float> reference(2, 257), actual(2, 257);
    MidiBuffer notes;
    notes.addEvent(MidiMessage::noteOn(1, 69, .5f), 13);
    notes.addEvent(MidiMessage::noteOn(1, 57, 1.f), 13);
    notes.addEvent(MidiMessage::noteOn(1, 81, .7f), 93);
    auto compare = [&] {
        auto events = notes;
        ram.processBlock(reference, notes);
        disk.processBlock(actual, events);
        for (int ch = 0; ch < 2; ++ch) {
            actual.addFrom(ch, 0, reference, ch, 0, 257, -1.f);
        }
        check(actual.getMagnitude(0, 257) < 1.e-6f, "streamed vs resident stereo PCM");
    };
    for (int i = 0; i < 82000; i += 257) {
        compare();
        if (i == 25700) {
            check(reference.getMagnitude(0, 257) > .01f, "audible beyond the cached attack");
        }
    }
    for (auto* synth : { &ram, &disk }) {
        synth->playback.enqueue({ Audition::Play, 69, 127, 36000 });
    }
    compare();
    check(reference.getMagnitude(0, 257) > .01f, "seek into tail");
}

void verifyReadAhead(const Instrument& single) {
    const auto source = single.zones.front().sample;
    const auto cached = source->withAttack(0);
    Amaranth::SampleStream stream(1);
    stream.prepare({ cached.get() });
    const auto attack = stream.read(0, *cached, 0, false);
    check(attack.audio && attack.end == 11025, "immediate 250 ms attack");
    const auto deadline = Time::getMillisecondCounterHiRes() + 3000.;
    Amaranth::SampleStream::Window tail;
    do {
        Thread::sleep(2);
        tail = stream.read(0, *cached, attack.end, false);
    } while (!tail.audio && !tail.failed && Time::getMillisecondCounterHiRes() < deadline);
    check(tail.audio && tail.audio->getSample(0, attack.end + 17 - tail.first) ==
            source->audio.getSample(0, attack.end + 17), "live worker hands off to disk");
    auto trimmed = cached->withAttack(31000);
    check(trimmed && trimmed->attackStart() == 31000, "recache outside old attack");
    const auto file = source->file.getSiblingFile("removed.wav");
    tone(file, 330);
    AudioFormatManager formats;
    formats.registerBasicFormats();
    Amaranth::CachedAudio other, missing;
    check(other.load(formats, file, 44100) && missing.prepareAttack(other, 0, .25, 4)
            && file.deleteFile(), "remove newly loaded file");
    stream.prepare({ &missing });
    const auto hit = stream.read(0, missing, 0, false);
    check(hit.audio && hit.audio->getMagnitude(0, hit.end) > .1f, "attack survives missing disk");
    check(stream.read(0, missing, hit.end, true).failed, "missing tail cannot reuse previous source");
    stream.release(0);
}

void verifyMap(const File& dir, const File& a, Instrument map) {
    std::atomic<bool> cancel {};
    Import clip;
    clip.load({ a.getFullPathName() }, map, cancel, { 100, 4510 });
    check(clip.action == Import::Action::Replace, "same velocity and root replace a sample");
    String error;
    auto restored = Instrument::restore(clip.result.save(), error);
    const auto* zone = restored.find(69, 127);
    check(zone && zone->start == 100 && zone->end == 4510 && zone->low == 60, "trim and split recall");
    const auto extra = dir.getChildFile("A6.wav");
    tone(extra, 1760);
    Import addition;
    addition.load({ extra.getFullPathName() }, restored, cancel);
    check(addition.result.find(60, 127)->low == 60 && addition.result.zones.size() == 4, "preserve manual split");
    check(addition.action == Import::Action::Add, "new root adds a sample");
    auto& expanded = addition.result;
    expanded.zones.back().root -= 1;
    expanded.map(Instrument::Splits::Preserve);
    check(expanded.find(60, 127)->low == 60, "root edit retains distant manual split");
    expanded.map();
    check(expanded.find(69, 127)->low == 64, "explicit auto-map restores midpoints");
    auto layer = map.zones[1];
    layer.velocityHint = 40;
    map.zones.push_back(layer);
    map.map();
    check(map.find(69, 40)->velocityHint == 40 && map.find(69, 41)->velocityHint == 127, "velocity crossover");
    check(map.choices(1, true) == Range<int>(58, 70) && map.choices(2, false) == Range<int>(69, 81),
            "permitted splits skip velocity layers");
    check(map.choices(0, true) == Range<int>(0, 1) && map.choices(3, false) == Range<int>(127, 128),
            "outer boundaries fixed");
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
    check(relink.action == Import::Action::Relink, "relink does not replace a root");
    check(linked && linked->sample->audio.getNumSamples() && linked->start == 100 && linked->low == 60, "relink");

    auto external = patchState("External map");
    external.appendChild(zoneState(missing, 42, 0, 127, { 1, 128 }), nullptr);
    auto pending = Instrument::restore(external, error);
    pending = Instrument::restore(pending.save(), error);
    Import replacement;
    replacement.load({ a.getFullPathName() }, pending, cancel, {}, 0);
    const auto* full = replacement.result.find(42, 100);
    check(full && full->root == 42 && full->end > 1 && full->end == full->sample->frames, "full-length relink");
    external.getChild(0).setProperty("file", a.getFullPathName(), nullptr);
    const auto complete = Instrument::restore(external, error);
    check(complete.zones.front().end == full->end, "full-length external source");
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

template<class Control>
Control& control(Component& editor, const String& name = {}) {
    for (auto* child : editor.getChildren()) {
        if (auto* item = dynamic_cast<Control*>(child); item && (name.isEmpty() || item->getName() == name)) {
            return *item;
        }
    }
    throw std::runtime_error(("Control missing " + name).toStdString());
}

void verifyLayerEditing(Instrument data) {
    auto soft = data.zones.front();
    soft.velocityHint = 32;
    data.zones.push_back(soft);
    data.map();
    Processor synth;
    synth.prepareToPlay(44100, 1024);
    synth.publish(data);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    auto& view = control<Viewport>(*editor);
    auto& map = dynamic_cast<KeyMap&>(*view.getViewedComponent());
    auto& keys = control<AmaranthMidiKeyboard>(map);
    auto& ceiling = control<ComboBox>(*editor, "Maximum velocity");
    auto& gain = control<Slider>(*editor, "Sample gain");
    const juce::Point<float> start(keys.getRectangleForKey(69).getCentreX(), map.velocityHeight() * 95.f / 127.f);
    auto event = [&](float delta) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), start.translated(0.f, delta),
                ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &map, &map, Time::getCurrentTime(),
                start, Time::getCurrentTime(), 1, delta != 0.f);
    };
    map.select(0);
    const int version = synth.revision.load();
    map.mouseDown(event(0));
    map.mouseDrag(event(-20));
    check(ceiling.getSelectedId() > 50 && synth.revision == version, "velocity split follows actual MIDI height");
    map.mouseUp(event(-20));
    check(synth.revision == version + 1, "one edit per boundary drag");
    check(editor->keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)) && ceiling.getSelectedId() == 32,
            "undo velocity split");
    ceiling.setSelectedId(63, sendNotificationSync);
    gain.setValue(-6., sendNotificationSync);
    auto& minimum = control<ComboBox>(*editor, "Minimum velocity");
    minimum.setSelectedId(12, sendNotificationSync);
    String warning;
    int revision;
    const auto restored = Instrument::restore(synth.snapshot(warning, revision).save(), warning);
    check(!restored.find(69, 11) && restored.find(69, 12)->gainDb == -6.f
            && restored.find(69, 63)->gainDb == -6.f && restored.find(69, 64)->gainDb == 0.f,
            "saved rectangles match playback and leave outer silence");
    AudioBuffer<float> block(2, 1024);
    const auto render = [&](int velocity) {
        synth.prepareToPlay(44100, 1024);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1, 69, (uint8_t) velocity), 0);
        synth.processBlock(block, midi);
        return block.getMagnitude(0, 1024) / velocity;
    };
    const float low = render(63);
    const float high = render(64);
    check(high > 0 && std::abs(low / high - Decibels::decibelsToGain(-6.f)) < .001f, "gain affects just one layer");
    check(render(11) == 0.f, "unmapped velocities stay silent");
    auto legacy = data.save();
    for (auto item : legacy) {
        item.removeProperty("velocityMin", nullptr);
        item.removeProperty("velocityMax", nullptr);
    }
    legacy.getChild(1).setProperty("velocity", 100, nullptr);
    const auto previous = Instrument::restore(legacy, warning);
    check(previous.find(69, 32) == &previous.zones[0] && previous.find(69, 33) == &previous.zones[1]
            && previous.find(69, 127) == &previous.zones[1], "older maps retain outer coverage");
}

void verifyShortSample(const File& dir, Instrument existing) {
    const auto file = dir.getChildFile("Short_C3.wav");
    AudioBuffer<float> hit(1, 2205);
    hit.clear();
    hit.setSample(0, 400, .8f);
    WavAudioFormat format;
    std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(file.createOutputStream().release(),
            44100, 1, 24, {}, 0));
    check(writer && writer->writeFromAudioSampleBuffer(hit, 0, hit.getNumSamples()), "write short sample");
    writer.reset();
    std::atomic<bool> cancel {};
    Import result;
    result.load({ file.getFullPathName() }, existing, cancel);
    auto& zone = result.result.zones[result.selection];
    check(zone.root == 60 && zone.review && zone.sample->periods.empty(), "untracked C3 uses Strata naming");
    const double interval = .05 / 8;
    StringArray labels;
    for (int i = 0; i < 8; ++i) {
        labels.addIfNotAlreadyThere(Waveform::timeLabel(i * interval, interval));
    }
    check(Waveform::trimLabel(.025, interval) == "25.00 ms" && Waveform::trimLabel(.0251, interval) == "25.10 ms",
            "fixed millisecond trim precision");
    check(Waveform::trimLabel(1., .125) == "1.000 s" && Waveform::trimLabel(.001, .125) == "0.001 s",
            "fixed second trim precision across the whole source");
    check(labels.size() == 8 && labels[4] == "25 ms", "distinct short sample ruler ticks");

    Processor synth;
    synth.publish(result.result);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    auto& view = control<Viewport>(*editor);
    auto& keys = dynamic_cast<KeyMap&>(*view.getViewedComponent());
    keys.select(result.selection);
    auto& mode = control<ToggleButton>(*editor, "Timestretch");
    auto& fade = control<Slider>(*editor, "Crossfade");
    check(!mode.getToggleState() && !fade.isEnabled() && synth.cycles->get(),
            "fallback reflects the selected source without changing global playback");
    control<TextButton>(*editor, "Accept C3").onClick();
    String error;
    int version = 0;
    check(!synth.snapshot(error, version).find(60, 127)->review, "accept assigned root without changing note");
    auto& skin = control<Amaranth::Properties::PropertySegmentedSelector>(*editor, "Appearance");
    skin.setSelectedValue("light", sendNotificationSync);
    check(synth.light && skin.selectedValue() == "light", "light theme select");
    synth.setLight(false);
    check(!synth.light, "host theme");
    skin.setSelectedValue("dark", sendNotificationSync);
    auto& tune = control<Slider>(*editor, "Tune");
    check(tune.getTextFromValue(-1) == "-1 cent" && tune.getTextFromValue(2) == "2 cents"
            && tune.getValueFromText("-99 cents") == -99, "read and enter pitch units");
    auto& range = control<ComboBox>(*editor, "Low");
    check(!range.isItemEnabled(1) && range.isItemEnabled(61), "impossible split disabled");
    check(editor->keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0))
            && control<TextButton>(*editor, "Accept C3").isVisible() && !mode.getToggleState(),
            "undo restores the reviewed zone and its warning");
    keys.select(0);
    check(mode.getToggleState() && fade.isEnabled(), "tonal selection restores timestretch");
    mode.setToggleState(false, sendNotificationSync);
    check(!synth.cycles->get() && !fade.isVisible(), "turn off timestretch and hide crossfade");
    MemoryBlock state;
    synth.getStateInformation(state);
    check(!(bool) ValueTree::readFromData(state.getData(), state.getSize()).getProperty("Cycles", true),
            "retain the original patch key");
    *synth.cycles = true;
    synth.setStateInformation(state.getData(), (int) state.getSize());
    check(!mode.getToggleState() && !synth.cycles->get(), "restore earlier timestretch setting");
}

void verifyRetrigger(const Instrument& instrument) {
    Processor synth;
    synth.prepareToPlay(44100, 128);
    synth.publish(instrument);
    *synth.attack = 0;
    *synth.sustain = 100;
    AudioBuffer<float> block(2, 128);
    MidiBuffer midi;
    for (auto action : { Audition::Play, Audition::KeyOn }) {
        synth.prepareToPlay(44100, 128);
        synth.playback.enqueue({ action, 69, 127 });
        synth.processBlock(block, midi);
        const float last = block.getSample(0, 127);
        if (action == Audition::KeyOn) {
            synth.playback.enqueue({ Audition::KeyOff, 69 });
        }
        synth.playback.enqueue({ action, 69, 127 });
        synth.processBlock(block, midi);
        check(std::abs(last) > .2f && std::abs(block.getSample(0, 0) - last) < .02f,
                "retrigger keeps the sounding voice continuous");
        synth.playback.enqueue({ Audition::Stop });
        synth.processBlock(block, midi);
        check(block.getMagnitude(48, 80) == 0.f, "stop releases all overlapping editor voices");
    }
}

void verifyGestures(const Instrument& instrument) {
    Processor synth;
    const bool streamed = instrument.zones.front().sample->streamed();
    synth.setNonRealtime(streamed);
    synth.prepareToPlay(44100, 128);
    synth.publish(instrument);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    editor->setSize(940, 635);
    auto& wave = control<Waveform>(*editor);
    auto drag = [&](int x, int distance) {
        auto event = [&](int delta) {
            return MouseEvent(Desktop::getInstance().getMainMouseSource(), { (float) (x + delta), 80.f },
                    ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &wave, &wave, Time::getCurrentTime(),
                    { (float) x, 80.f }, Time::getCurrentTime(), 1, delta != 0);
        };
        wave.mouseDown(event(0));
        wave.mouseDrag(event(distance));
        wave.mouseUp(event(distance));
    };
    const int version = synth.revision.load();
    drag(wave.getWidth() / 2, 35);
    AudioBuffer<float> output(2, 128);
    MidiBuffer midi;
    synth.processBlock(output, midi);
    check(synth.revision == version && output.getMagnitude(0, 128) > 0.f && synth.playback.auditioning
            && std::abs(synth.playback.cursor.load() - .5f) < .01f, "plot seeks without editing the map");
    control<Amaranth::Toolbar::IconButton>(*editor, "Play").onClick();
    synth.processBlock(output, midi);
    check(output.getMagnitude(48, 80) == 0.f && !synth.playback.auditioning, "fade out stopped audition");
    check(editor->keyPressed(KeyPress(KeyPress::spaceKey)), "Space starts audition");
    synth.processBlock(output, midi);
    check(synth.playback.auditioning && output.getMagnitude(0, 128) > 0.f, "Space plays selected sample");
    check(editor->keyPressed(KeyPress(KeyPress::spaceKey)), "Space stops audition");
    synth.processBlock(output, midi);
    check(!synth.playback.auditioning, "Space releases preview");
    String error;
    int revision = 0;
    auto start = [&] { return synth.snapshot(error, revision).zones.front().start; };
    drag(5, streamed ? 235 : 35);
  #if JUCE_MAC
    if (streamed) {
        const auto deadline = Time::getMillisecondCounterHiRes() + 3000.;
        while (synth.revision == version && Time::getMillisecondCounterHiRes() < deadline) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .01, false);
        }
        check(synth.snapshot(error, revision).zones.front().sample->attackStart() == start(), "refresh trimmed attack");
    }
  #endif
    const int trimmed = start();
    check(trimmed > 0 && revision == version + 1, "trim handle commits one edit");
    const int command = ModifierKeys::commandModifier;
    check(editor->keyPressed(KeyPress('Z', command, 0)) && start() == 0, "undo trim");
    check(editor->keyPressed(KeyPress('Z', command | ModifierKeys::shiftModifier, 0)) && start() == trimmed, "redo trim");
}

void verifyView(const Instrument& dense) {
    Processor synth;
    synth.publish(dense);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    editor->setSize(940, 635);
    auto& view = control<Viewport>(*editor);
    view.setViewPosition(850, 0);
    auto centre = [&] {
        return (view.getViewPositionX() + view.getWidth() * .5f) / view.getViewedComponent()->getWidth();
    };
    auto& keys = control<AmaranthMidiKeyboard>(*view.getViewedComponent());
    auto& root = control<ComboBox>(*editor, "Root");
    const int selected = root.getSelectedId();
    const auto target = keys.getRectangleForKey(77).getCentre();
    MouseEvent click(Desktop::getInstance().getMainMouseSource(), target, ModifierKeys::leftButtonModifier,
            0, 0, 0, 0, 0, &keys, &keys, Time::getCurrentTime(), target, Time::getCurrentTime(), 1, false);
    auto& component = static_cast<Component&>(keys);
    component.mouseDown(click);
    component.mouseUp(click);
    check(root.getSelectedId() == selected && selected != 78, "audition keeps selection");
    const int width = keys.getWidth();
    const auto pointer = juce::Point<float>(view.getViewPositionX() + 140.f, 40.f);
    MouseEvent event(Desktop::getInstance().getMainMouseSource(), pointer, {}, 0, 0, 0, 0, 0,
            &keys, &keys, Time::getCurrentTime(), pointer, Time::getCurrentTime(), 1, false);
    component.mouseWheelMove(event, { 0.f, .5f, false, true, false });
    check(keys.getWidth() > width && std::abs((view.getViewPositionX() + 140.f)
            - pointer.x * keys.getWidth() / width) <= 1.f, "keys zoom the map at the pointer");
    const float before = centre();
    editor->setSize(960, 635);
    check(std::abs(before - centre()) * view.getViewedComponent()->getWidth() <= 1.f, "resize retains panned notes");
    check(!control<ComboBox>(*editor, "Low").isEnabled() && !control<ComboBox>(*editor, "High").isEnabled(),
            "chromatic neighbours have no alternate boundary");
}

void verifyEnvelopeGrid() {
    Processor synth;
    *synth.attack = 0.f;
    *synth.decay = 0.f;
    *synth.release = 0.f;
    for (bool light : { false, true }) {
        const Amaranth::InstrumentTheme theme(light);
        EnvelopeEditor curve(synth, theme);
        curve.setSize(270, 140);
        auto snapshot = [&](float sustain) {
            *synth.sustain = sustain;
            return curve.createComponentSnapshot(curve.getLocalBounds().reduced(20));
        };
        const auto empty = snapshot(0.f);
        const auto full = snapshot(100.f);
        Array<Colour> across, down, filled;
        for (int x = 0; x < empty.getWidth(); ++x) {
            across.addIfNotAlreadyThere(empty.getPixelAt(x, 10));
            filled.addIfNotAlreadyThere(full.getPixelAt(x, 10));
        }
        for (int y = 0; y < empty.getHeight(); ++y) {
            down.addIfNotAlreadyThere(empty.getPixelAt(10, y));
        }
        // Outside the fill each scan crosses only the base, minor and major lines.
        check(across.size() == 3 && down.size() == 3, "clean two-level envelope grid on both axes");
        check(filled.size() > across.size(), "pigment confined to the envelope fill");
    }
}

void verifyCrossfade() {
    for (bool light : { false, true }) {
        Processor synth;
        synth.setLight(light);
        std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
        auto& mode = control<ToggleButton>(*editor, "Timestretch");
        auto& cross = control<Slider>(*editor, "Crossfade");
        const auto area = mode.getBounds().withRight(cross.getRight()).withLeft(mode.getRight());
        const Amaranth::InstrumentTheme theme(light);
        auto matches = [](Colour a, Colour b) {
            return std::abs(a.getRed() - b.getRed()) < 32 && std::abs(a.getGreen() - b.getGreen()) < 32
                    && std::abs(a.getBlue() - b.getBlue()) < 32;
        };
        auto separation = [&](int percent) {
            cross.setValue(percent, sendNotificationSync);
            auto image = editor->createComponentSnapshot(area);
            // Above the midpoint the outgoing stroke must be left of the incoming one.
            const int y = image.getHeight() / 3;
            int left = -1, right = -1;
            for (int x = 0; x < image.getWidth(); ++x) {
                const auto pixel = image.getPixelAt(x, y);
                if (matches(pixel, theme.master)) {
                    left = x;
                }
                if (matches(pixel, theme.copper)) {
                    right = x;
                }
            }
            check(right >= 0 && (percent == 0 || left >= 0), "visible crossfade strokes");
            return left < 0 ? 0 : right - left;
        };
        const int cut = separation(0);
        const int quarter = separation(25);
        const int half = separation(50);
        check(cut == 0 && quarter > 0 && std::abs(half - 2 * quarter) <= 2, "fade width follows the control");
    }
}

void verifyDialPointer() {
    Amaranth::Properties::DialColours palette {};
    palette.pointer = Colours::white;
    for (float value : { 0.f, .5f, 1.f }) {
        Image dial(Image::ARGB, 42, 42, true);
        Graphics g(dial);
        paintRotaryDial(g, dial.getBounds().toFloat(), value, .5f, palette);
        RectangleList<int> hand;
        dial.createSolidAreaMask(hand, .5f);
        const auto centre = dial.getBounds().getCentre();
        const auto tip = hand.getBounds().getCentre();
        check(!hand.isEmpty() && tip.getDistanceFrom(centre) > 13.f, "pointer stays outside the dial face");
        check((tip.x - centre.x) * (value - .5f) > 0 || (value == .5f && tip.y < centre.y),
                "pointer follows the value independently of the reset tick");
    }
}

void verifyIcons() {
    using namespace Amaranth::Toolbar;
    for (int i = 0; i < (int) Icon::Count; ++i) {
        Image image(Image::ARGB, 30, 28, true);
        Graphics g(image);
        g.setColour(Colours::white);
        paintIcon(g, (Icon) i, { 15.f, 14.f }, 20.f);
        RectangleList<int> ink;
        image.createSolidAreaMask(ink, .5f);
        check(!ink.isEmpty() && Rectangle<int>(5, 4, 20, 20).contains(ink.getBounds()), "toolbar artwork coverage");
    }
}

#if JUCE_MAC
void verifyPlots(const Instrument& single) {
    Processor synth;
    synth.publish(single);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    auto& wave = control<Waveform>(*editor);
    auto& attack = control<Slider>(*editor, "Attack");
    auto snapshot = [&] {
        return wave.createComponentSnapshot(wave.getLocalBounds().withTrimmedTop(30).withTrimmedBottom(60));
    };
    auto densityVisible = [&] {
        const auto image = snapshot();
        int columns = 0;
        for (int x = 12; x < image.getWidth() - 12; x += 10) {
            for (int y = 0; y < image.getHeight(); ++y) {
                const auto pixel = image.getPixelAt(x, y);
                if (pixel.getRed() > pixel.getGreen() + 40) {
                    ++columns;
                    break;
                }
            }
        }
        return columns > image.getWidth() / 20;
    };
    const auto deadline = Time::getMillisecondCounterHiRes() + 3000.;
    while (!densityVisible() && Time::getMillisecondCounterHiRes() < deadline) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .02, false);
    }
    check(densityVisible(), "initial density plot");
    for (int width : { 940, 1200, 980 }) {
        editor->setSize(width, 670);
        check(densityVisible(), "keep density visible throughout resize");
    }
    auto overlayInk = [&] {
        const auto image = snapshot();
        const auto accent = Amaranth::InstrumentTheme().master;
        int count = 0;
        for (int y = 0; y < image.getHeight(); ++y) {
            for (int x = 0; x < image.getWidth(); ++x) {
                count += image.getPixelAt(x, y) == accent;
            }
        }
        return count;
    };
    const auto baseline = overlayInk();
    attack.setValue(140., sendNotificationSync);
    check(overlayInk() == baseline, "changing ADSR leaves the main waveform unobstructed");
    auto& curve = control<EnvelopeEditor>(*editor);
    const auto& release = control<Slider>(*editor, "Release");
    check(attack.getX() == curve.getX() && release.getRight() == curve.getRight(),
            "ADSR controls span the envelope plot");
    const float width = curve.getWidth();
    const float peak = 10.f + (width - 44.f) / 3.f * (float) attack.valueToProportionOfLength(140.);
    auto drag = [&](juce::Point<float> start, juce::Point<float> delta) {
        auto event = [&](juce::Point<float> point) {
            return MouseEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                    0, 0, 0, 0, 0, &curve, &curve, Time::getCurrentTime(), start, Time::getCurrentTime(), 1, point != start);
        };
        curve.mouseDown(event(start));
        curve.mouseDrag(event(start + delta));
        curve.mouseUp(event(start + delta));
    };
    drag({ (peak + 10.f) * .5f, curve.getHeight() * .5f }, { -7.f, -12.f });
    const auto bend = synth.curves[0].get();
    check(bend.value(.5) > .58 && synth.attack->get() == 140.f, "bend automation segment without moving endpoint");
    drag({ peak, 10.f }, { 5.f, 0.f });
    check(synth.attack->get() > 140.f && bend == synth.curves[0].get(), "drag envelope endpoint without losing curve");
    MemoryBlock state;
    synth.getStateInformation(state);
    Processor restored;
    restored.setStateInformation(state.getData(), (int) state.getSize());
    check(restored.curves[0].get() == bend, "persist envelope bends");
    attack.setValue(0., sendNotificationSync);
    drag({ 10.f, 10.f }, { 12.f, 0.f });
    check(synth.attack->get() > 0.f, "zero attack handle is draggable from the left edge");
    drag({ 22.f, 10.f }, { -12.f, 0.f });
    check(synth.attack->get() == 0.f && attack.getValue() == 0., "return attack to the time origin");
}

void verifyCurvedGain(const Instrument& instrument) {
    Processor synth;
    synth.prepareToPlay(44100, 221);
    synth.publish(instrument);
    *synth.attack = 10;
    *synth.release = 10;
    *synth.curves[0].y = .95f;
    *synth.curves[2].y = .02f;
    AudioBuffer<float> audio(2, 221);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, 69, 1.f), 0);
    synth.processBlock(audio, midi);
    const auto gain = [&](int frame) {
        const float sample = instrument.zones[0].sample->audio.getSample(0, frame);
        return audio.getSample(0, 220) / (sample * Decibels::decibelsToGain(synth.gain->get()));
    };
    const double attack = synth.curves[0].get().value(221. / 441.);
    check(std::abs(gain(220) - attack) < .001, "attack uses displayed bend");
    midi.addEvent(MidiMessage::noteOff(1, 69), 0);
    synth.processBlock(audio, midi);
    const double release = 1. - synth.curves[2].get().value(221. / 441.);
    check(std::abs(gain(441) - attack * release) < .001, "release from instantaneous curved level");
    synth.prepareToPlay(44100, 221);
    *synth.attack = 0;
    *synth.sustain = 100;
    midi.addEvent(MidiMessage::noteOn(1, 69, 1.f), 0);
    synth.processBlock(audio, midi);
    check(std::abs(audio.getSample(0, 4) - instrument.zones[0].sample->audio.getSample(0, 4)
            * Decibels::decibelsToGain(synth.gain->get())) < .001f, "zero attack skips the bent attack stage");
}

void verifyDrop(const File& file) {
    Processor synth;
    synth.prepareToPlay(44100, 256);
    std::unique_ptr<AudioProcessorEditor> editor(synth.createEditor());
    editor->setSize(940, 635);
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
        const auto& confirm = control<TextButton>(*editor, "Apply map");
        const auto& skin = control<Amaranth::Properties::PropertySegmentedSelector>(*editor, "Appearance");
        check(confirm.isVisible() && confirm.getRight() < skin.getX(), "import actions clear appearance at minimum width");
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
    const auto& preview = zone.sample->overview;
    check(preview.isValid() && preview.getFormat() == Image::SingleChannel, "cached waveform mask");
    verifyDownsampling(dir);
    verifyIcons();
    verifyDialPointer();
    verifyEnvelopeGrid();
    verifyCrossfade();
    verifyLayerEditing(single.result);
    verifyRetrigger(single.result);
    verifyGestures(single.result);
  #if JUCE_MAC
    verifyPlots(single.result);
    verifyCurvedGain(single.result);
    auto cached = single.result;
    cached.zones.front().sample = zone.sample->withAttack(0);
    verifyGestures(cached);
  #endif
    verifyStorage(single.result);
    verifyReadAhead(single.result);
    verifyMonoPlayback(single.result);
    comparePlayback(single.result, true, 44100);
    comparePlayback(single.result, true, 48000);
    comparePlayback(single.result, false, 48000);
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
    verifyShortSample(dir, map);
    auto dense = chromatic(dir);
    verifyView(dense);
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
