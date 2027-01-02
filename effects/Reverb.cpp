#include <numeric>

#include <Algo/ConvReverb.h>
#include <Audio/CycleDsp/ReverbKernel.h>

#include <ReverbAssets.h>

#include "Audio/PreparedSlots.h"
#include "reverb/State.h"

namespace Effects {

class Reverb final : public Processor, private Thread {
public:
    Reverb() :
            Processor(9, {
                { "length", "Length", "s", 0.1f, 6, 2, 0.01f },
                { "preDelay", "Pre-delay", "ms", 0, 250, 12, 0.1f, 0.5f },
                { "noise", "Noise seed", "", 0, 999, 3, 1, 1, false, {}, "Variation",
                        "Choose a different reflection pattern." },
                { "attack", "Attack", "ms", 1, 600, 96, 0.1f, 0.5f },
                { "highPass", "Low cut", "%", 0, 100, 20 },
                { "early", "Early", "dB", -48, 12, 0 },
                { "body", "Body", "dB", -48, 18, -10 },
                { "tail", "Tail", "dB", -48, 24, -40 },
                { "mix", "Mix", "%", 0, 100, 30, 0.1f, 1, false, {}, "Wet mix",
                        "Blend the original signal with the reverb. At 100% only the reverb remains." },
                { "preDelayRight", "Right pre-delay", "ms", 0, 250, 12, 0.1f, 0.5f, true },
                { "attackRight", "Right attack", "ms", 1, 600, 96, 0.1f, 0.5f, true },
                { "earlyRight", "Right early", "dB", -48, 12, 0, 0.1f, 1, true },
                { "bodyRight", "Right body", "dB", -48, 18, -10, 0.1f, 1, true },
                { "tailRight", "Right tail", "dB", -48, 24, -40, 0.1f, 1, true }
            }, { { "Impulse", 3 }, { "Envelope", 5 }, { "Output", 1 } })
        ,   Thread("Impulse designer") {
        tail.channels[0].mesh = TailMesh::sweep(6400, 500, 1.65f, -16);
        program("Default", {}, { TailEnvelope().save(), tail.channels[0].mesh.save() });
        const SettingsList sweep { {"length", 2.4f}, {"body", -9}, {"tail", -37}, {"mix", 42} };
        program("Falling cutoff", sweep, { TailEnvelope().save(), tail.channels[0].mesh.save() });
        program("Rising cutoff", sweep, { TailEnvelope().save(), TailMesh::sweep(500, 6400, 1.65f, -16).save() });
        auto notch = TailMesh::sweep(300, 4600, 1.85f, 1);
        notch.pair = -1;
        for (int i : { 0, 1 }) {
            notch.rails[2][i].phase = std::log2((i ? 2300 : 160) / TailMesh::firstHz) / TailMesh::octaves;
            notch.rails[2][i].bend = notch.rails[3][i].bend;
            notch.rails[3][i].db = -14;
        }
        program("Moving notch", sweep, { TailEnvelope().save(), notch.save() });
        ValueTree right("Right");
        auto bloom = TailMesh::sweep(7500, 2350, 1.6f, -16);
        for (int i : { 3, 4 }) {
            bloom.rails[i].front().bend = { { 0.7, 0.22 }, 0.12 };
        }
        TailDesign { {}, bloom }.save(right);
        program("Stereo bloom", { {"length", 2.4f}, {"preDelayRight", 37}, {"attackRight", 268}, {"mix", 42} },
                { TailEnvelope().save(), TailMesh::sweep(7500, 480, 1.6f, -16).save(), right });
        room("Small Studio", 0.42f, 2, 14, 16, -18, -46, -8);
        room("Warm Room", 0.92f, 5, 38, 23, -11, -44, -12);
        room("Bright Plate", 1.65f, 3, 21, 22, -7, -42, 5);
        room("Concert Hall", 2.75f, 9, 56, 26, -9, -44, -6);
        room("Dark Chamber", 1.9f, 7, 40, 28, -8, -40, -16);
        room("Cathedral", 5.4f, 12, 107, 32, -5, -38, -10);
        TailEnvelope gate;
        gate.points[1].time = 0.6;
        gate.points.insert(gate.points.begin() + 2, { 0.65, -48 });
        program("Gated", { {"length", 0.65f}, {"attack", 19}, {"body", -2}, {"tail", -48}, {"mix", 32} },
                { gate.save() });
        TailEnvelope reverse;
        reverse.points[1].time = 0.78;
        reverse.points[0].bend = { { 0.68, 0.27 }, 0.6 };
        program("Reverse Bloom", { {"length", 1.6f}, {"attack", 35}, {"early", -46}, {"body", -8},
                {"tail", 4}, {"mix", 38} }, { reverse.save() });
        program("Neutral", { {"mix", 0} }, { TailEnvelope().save() });
    }

    ~Reverb() override { stopThread(-1); }

    double getTailLengthSeconds() const override { return value(0) + 256 / rate.load(); }

    void prepareToPlay(double hz, int frames) override {
        stopThread(-1);
        slots.reset();
        rate = hz;
        wet.setSize(2, frames);
        fading.setSize(2, frames);
        fade.reset(hz, 0.05);
        preparePing(hz);
        last = settings();
        edit = tail.edits.load();
        build(last);
        active = prepareResponse();
        analyzed = false;
        reset();
        startThread();
    }

    void releaseResources() override { stopThread(-1); }
    void reset() override {
        if (active) {
            active->clear();
        }
        fade.setCurrentAndTargetValue(1.f);
        pingOffset = ping.getNumSamples();
        tail.audition = false;
        elapsed = -1;
        tail.playhead = -1;
        pingReady = false;
        settleFrames = 0;
    }

    void process(AudioBuffer<float>& audio) override {
        const bool trigger = pingReady.exchange(false);
        if (!fade.isSmoothing() && slots.consume()) {
            // The reader owns the outgoing response until the next consume.
            // Only the worker destroys retired responses.
            active.swap(slots.current());
            fade.setCurrentAndTargetValue(0.f);
            fade.setTargetValue(1.f);
            settleFrames = roundToInt(rate.load() * 0.05);
        }
        addPing(audio, trigger);
        const int count = audio.getNumSamples();
        const bool silent = audio.getMagnitude(0, count) == 0.f;
        active->process(audio, wet, silent);
        if (fade.isSmoothing()) {
            slots.current()->process(audio, fading, silent);
            for (int c = 0; c < 2; ++c) {
                wet.addFrom(c, 0, fading, c, 0, count, -1.f);
            }
            fade.applyGain(wet, count);
            for (int c = 0; c < 2; ++c) {
                wet.addFrom(c, 0, fading, c, 0, count);
            }
        }
        const float mix = value(8) / 100;
        audio.applyGain(1 - mix);
        for (int c = 0; c < 2; ++c) {
            audio.addFrom(c, 0, wet, c, 0, count, mix);
        }
    }

    int revision() const override { return tail.revision.load(); }
    int editorWidth() const override { return 1152; }
    int plotHeight() const override { return 492; }
    bool centredPresets() const override { return true; }

    int dialPosition(int index) const override {
        constexpr int positions[] { 0, 3, 1, 4, 2, 5, 6, 7, 8 };
        return positions[index];
    }

    String dialParameter(const Control& control) const override {
        if (tail.side() == 1 && state.getParameter(control.id + "Right")) {
            return control.id + "Right";
        }
        return control.id; }

    std::unique_ptr<Component> createOverlay(Component& editor) override {
        return createTailEditor(*this, tail, editor);
    }

private:
    void room(String name, float seconds, float delay, float attack, float mix, float body,
            float end, float colour) {
        TailMesh mesh;
        for (auto& rail : mesh.rails) {
            auto& endPoint = rail.back();
            endPoint.db = colour * jmax(0.f, 2 * endPoint.phase - 1);
        }
        program(name, { {"length", seconds}, {"preDelay", delay}, {"attack", attack}, {"mix", mix},
                {"body", body}, {"tail", end} }, { TailEnvelope().save(), mesh.save() });
    }

    void preparePing(double hz) {
        WavAudioFormat format;
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(
                new MemoryInputStream(ReverbAssets::Ping_wav, ReverbAssets::Ping_wavSize, false), true));
        if (!reader) {
            ping.setSize(1, 0);
            return;
        }
        const int frames = (int) reader->lengthInSamples;
        AudioBuffer<float> source(1, frames);
        reader->read(&source, 0, frames, 0, true, false);
        const double ratio = reader->sampleRate / hz;
        ping.setSize(1, roundToInt(frames / ratio));
        LagrangeInterpolator interpolator;
        interpolator.process(ratio, source.getReadPointer(0), ping.getWritePointer(0), ping.getNumSamples(), frames, 0);
    }

    void addPing(AudioBuffer<float>& audio, bool trigger) {
        if (trigger) {
            elapsed = 0;
            pingOffset = -settleFrames;
        }
        settleFrames = jmax(0, settleFrames - audio.getNumSamples());
        if (pingOffset < 0) {
            pingOffset = jmin(0, pingOffset + audio.getNumSamples());
            return;
        }
        if (elapsed >= 0) {
            elapsed += audio.getNumSamples();
            const float time = elapsed / (value(0) * rate.load());
            tail.playhead = time < 1 ? time : -1;
            if (time >= 1) {
                elapsed = -1;
            }
        }
        const int count = jmin(audio.getNumSamples(), ping.getNumSamples() - pingOffset);
        if (count > 0) {
            for (int ch = 0; ch < 2; ++ch) {
                audio.addFrom(ch, 0, ping, 0, pingOffset, count);
            }
            pingOffset += count;
        }
    }

    void appendState(ValueTree& tree) const override { tail.save(tree); }
    void restoreState(ValueTree& tree) override { tail.restore(tree); }

    void migrateState(ValueTree& tree) const override {
        auto room = tree.getChildWithProperty("id", "room");
        if (!room.isValid()) {
            return;
        }
        // Older projects express both arrival and rise with a single room
        // fraction. Convert at the original 48 kHz reference into editable ms.
        const float amount = jlimit(0.f, 1.f, (float) room["value"] / 100);
        const float length = tree.getChildWithProperty("id", "length")["value"];
        const float delay = amount * 450 / 48;
        auto damping = tree.getChildWithProperty("id", "damping");
        const float loss = (float) damping["value"] * 0.4f;
        auto old = tree.getChildWithName("TailMesh");
        auto mesh = TailMesh::load(old);
        for (auto& rail : mesh.rails) {
            for (auto& p : rail) {
                p.db = jmax(-18.f, p.db - loss * p.time * jmax(0.f, 2 * p.phase - 1));
            }
        }
        tree.removeChild(old, nullptr);
        tree.appendChild(mesh.save(), nullptr);
        room.setProperty("id", "preDelay", nullptr);
        room.setProperty("value", delay, nullptr);
        damping.setProperty("id", "attack", nullptr);
        damping.setProperty("value", jlimit(16.f, 107.f, length * amount * 30) - delay, nullptr);
        for (int i = 0; i < 5; ++i) {
            auto item = tree.getChildWithProperty("id", TailTiming::parameter(i, 0)).createCopy();
            item.setProperty("id", TailTiming::parameter(i, 1), nullptr);
            tree.appendChild(item, nullptr);
        }
    }

    using Settings = std::array<float, 14>;

    Settings settings() const {
        Settings result {};
        for (int i = 0; i < (int) result.size(); ++i) {
            if (i != 8 && (i < 9 || !tail.linked)) {
                result[i] = value(i);
            }
        }
        return result;
    }

    void run() override {
        while (!threadShouldExit()) {
            // A click immediately after a drag must follow that edit through the worker.
            const bool audition = tail.audition.exchange(false);
            const auto next = settings();
            const int revision = tail.edits.load();
            const bool changed = next != last || revision != edit;
            const bool show = tail.visible.load();
            if (changed) {
                build(next);
                last = next;
                edit = revision;
                slots.next() = prepareResponse();
                slots.publish();
            }
            if (show && (changed || !analyzed || shownSide != tail.side())) {
                updatePreview();
            }
            analyzed = show;
            if (audition) {
                pingReady = true;
            }
            wait(45);
        }
    }

    void updatePreview() {
        TailMesh mesh;
        bool linked;
        {
            const ScopedLock guard(tail.lock);
            linked = tail.linked;
            shownSide = tail.side();
            mesh = tail.channels[shownSide].mesh;
        }
        if (!map.isValid() || mappedRails != mesh.rails) {
            map = mesh.map();
            mappedRails = std::move(mesh.rails);
        }
        AudioBuffer<float> side(impulse.getArrayOfWritePointers() + shownSide, 1, impulse.getNumSamples());
        tail.publish(Amaranth::SignalPreview::render(linked ? impulse : side, rate.load(), 1200, 300), map);
    }

    void build(const Settings& s) {
        const int frames = 256 * (int) std::ceil(rate.load() * s[0] / 256);
        impulse.setSize(2, frames);
        TailDesign designs[2];
        bool linked;
        {
            const ScopedLock guard(tail.lock);
            linked = tail.linked;
            designs[0] = tail.channels[0];
            if (!linked) {
                designs[1] = tail.channels[1];
            }
        }
        CycleDsp::buildReverbKernel({ 0, 0, s[4] / 100, false, false },
                Buffer<float>(impulse.getWritePointer(0), frames),
                Buffer<float>(impulse.getWritePointer(1), frames), (unsigned) s[2]);
        const TailTiming timing[] { { s[1], s[3], { s[5], s[6], s[7] } },
                                    { s[9], s[10], { s[11], s[12], s[13] } } };
        for (int c = 0; c < (linked ? 1 : 2); ++c) {
            AudioBuffer<float> side(impulse.getArrayOfWritePointers() + c, 1, frames);
            auto& target = linked ? impulse : side;
            designs[c].mesh.apply(target, rate.load());
            timing[c].resolved(designs[c], s[0]).apply(target);
        }
    }

    struct Response {
        ConvReverb channels[2];
        int length {};
        int remaining {};

        void clear() {
            for (auto& channel : channels) {
                channel.clearHistory();
            }
            remaining = 0;
        }

        void process(AudioBuffer<float>& input, AudioBuffer<float>& output, bool silent) {
            const int count = input.getNumSamples();
            if (silent && remaining == 0) {
                output.clear(0, count);
                return;
            }
            for (int c = 0; c < 2; ++c) {
                channels[c].process({ input.getWritePointer(c), count }, { output.getWritePointer(c), count });
            }
            remaining = silent ? remaining - count : length;
            if (remaining <= 0) {
                clear();
            }
        }
    };

    std::unique_ptr<Response> prepareResponse() {
        auto response = std::make_unique<Response>();
        const int length = impulse.getNumSamples();
        response->length = length;
        // Match JUCE convolution's stereo normalization before partitioning.
        float energy = 0;
        for (int c = 0; c < 2; ++c) {
            auto* samples = impulse.getReadPointer(c);
            energy = jmax(energy, std::inner_product(samples, samples + length, samples, 0.f));
        }
        if (energy >= 1.e-8f) {
            impulse.applyGain(0.125f / std::sqrt(energy));
        }
        for (int c = 0; c < 2; ++c) {
            response->channels[c].init(128, 2048, { impulse.getWritePointer(c), length });
        }
        return response;
    }

    std::atomic<double> rate { 48000 };
    std::unique_ptr<Response> active;
    LinearSmoothedValue<float> fade;
    AudioBuffer<float> impulse;
    AudioBuffer<float> wet;
    AudioBuffer<float> fading;
    AudioBuffer<float> ping;
    std::atomic<bool> pingReady {};
    int settleFrames {};
    int pingOffset {};
    int elapsed = -1;
    TailState tail;
    Settings last {};
    int edit {};
    bool analyzed {};
    int shownSide {};
    Image map;
    std::vector<TailMesh::Rail> mappedRails;

    Amaranth::PreparedSlots<std::unique_ptr<Response>> slots;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Reverb(); }
