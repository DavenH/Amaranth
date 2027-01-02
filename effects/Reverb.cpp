#include <numeric>

#include <Algo/ConvReverb.h>
#include <Audio/CycleDsp/ReverbKernel.h>

#include <ReverbAssets.h>

#include "PreparedSlots.h"
#include "TailEditor.h"

namespace Effects {

class Reverb final : public Processor, private Thread {
public:
    Reverb() :
            Processor(9, {
                { "length", "Length", "s", 0.1f, 6, 2, 0.01f },
                { "room", "Room", "%", 0, 100, 45, 0.1f, 1, false, {}, "Room size",
                        "Larger rooms delay the first reflections and slow the buildup." },
                { "noise", "Noise seed", "", 0, 999, 0, 1, 1, false, {}, "Variation",
                        "Choose a different reflection pattern with the same room and decay settings." },
                { "damping", "Damping", "%", 0, 100, 30 },
                { "highPass", "Low cut", "%", 0, 100, 20 },
                { "early", "Early", "dB", -48, 12, 0 },
                { "body", "Body", "dB", -48, 18, -10 },
                { "tail", "Tail", "dB", -48, 24, -40 },
                { "mix", "Mix", "%", 0, 100, 30, 0.1f, 1, false, {}, "Wet mix",
                        "Blend the original signal with the reverb. At 100% only the reverb remains." }
            }, { { "Space", 3 }, { "Tone", 2 }, { "Envelope", 3 }, { "Output", 1 } })
        ,   Thread("Impulse designer") {
        program("Default", {}, { TailEnvelope().save() });
        room("Small Studio", 0.42f, 14, 55, 16, -18, -46, -8);
        room("Warm Room", 0.92f, 30, 62, 23, -11, -44, -12);
        room("Bright Plate", 1.65f, 22, 9, 22, -7, -42, 5);
        room("Concert Hall", 2.75f, 67, 36, 26, -9, -44, -6);
        room("Dark Chamber", 1.9f, 48, 78, 28, -8, -40, -16);
        room("Cathedral", 5.4f, 92, 47, 32, -5, -38, -10);
        TailEnvelope gate;
        gate.points[1].time = 0.6;
        gate.points.insert(gate.points.begin() + 2, { 0.65, -48 });
        program("Gated", { {"length", 0.65f}, {"room", 26}, {"body", -2}, {"tail", -48}, {"mix", 32} },
                { gate.save() });
        TailEnvelope reverse;
        reverse.points[1].time = 0.78;
        reverse.points[0].bend = { { 0.68, 0.27 }, 0.6 };
        program("Reverse Bloom", { {"length", 1.6f}, {"room", 50}, {"early", -46}, {"body", -8},
                {"tail", 4}, {"mix", 38}, {"damping", 12} }, { reverse.save() });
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
    int editorWidth() const override { return 1020; }
    int plotHeight() const override { return 382; }

    std::unique_ptr<Component> createOverlay(Component& editor) override {
        return createTailEditor(*this, tail, editor);
    }

private:
    void room(String name, float seconds, float size, float damping, float mix, float body,
            float end, float colour) {
        TailMesh mesh;
        for (auto& slice : mesh.slices) {
            for (auto& point : slice.points) {
                point.db = colour * slice.time * jmax(0.f, 2 * point.phase - 1);
            }
        }
        program(name, { {"length", seconds}, {"room", size}, {"damping", damping}, {"mix", mix},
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
            pingOffset = -settleFrames;
        }
        settleFrames = jmax(0, settleFrames - audio.getNumSamples());
        if (pingOffset < 0) {
            pingOffset = jmin(0, pingOffset + audio.getNumSamples());
            return;
        }
        const int count = jmin(audio.getNumSamples(), ping.getNumSamples() - pingOffset);
        if (count > 0) {
            for (int ch = 0; ch < 2; ++ch) {
                audio.addFrom(ch, 0, ping, 0, pingOffset, count);
            }
            pingOffset += count;
        }
    }

    void appendState(ValueTree& tree) const override {
        tree.appendChild(tail.snapshot().save(), nullptr);
        tree.appendChild(tail.meshSnapshot().save(), nullptr);
    }

    void restoreState(ValueTree& tree) override {
        const auto mesh = tree.getChildWithName("TailMesh");
        tail.replaceMesh(TailMesh::load(mesh));
        if (mesh.isValid()) {
            tree.removeChild(mesh, nullptr);
        }
        const auto saved = tree.getChildWithName("Tail");
        tail.replace(TailEnvelope::load(saved));
        if (saved.isValid()) {
            tree.removeChild(saved, nullptr);
        }
    }

    using Settings = std::array<float, 8>;

    Settings settings() const {
        return { value(0), value(1), value(2), value(3), value(4), value(5), value(6), value(7) };
    }

    void run() override {
        while (!threadShouldExit()) {
            // A click immediately after a drag must follow that edit through the worker.
            const bool audition = tail.audition.exchange(false);
            const auto next = settings();
            const int revision = tail.edits.load();
            const bool changed = next != last || revision != edit;
            const bool show = tail.visible.load();
            if (changed || (show && !analyzed)) {
                build(next);
                if (show) {
                    tail.publish(Amaranth::SignalPreview::render(impulse, rate.load(), 1200, 200));
                }
                analyzed = show;
                if (changed) {
                    last = next;
                    edit = revision;
                    slots.next() = prepareResponse();
                    slots.publish();
                }
            }
            if (audition) {
                pingReady = true;
            }
            wait(45);
        }
    }

    void build(const Settings& s) {
        auto curve = tail.snapshot();
        for (auto& point : curve.points) {
            if (point.anchor >= 0) {
                point.db = s[5 + point.anchor];
            }
        }
        const int frames = 256 * (int) std::ceil(rate.load() * s[0] / 256);
        impulse.setSize(2, frames);
        CycleDsp::buildReverbKernel({ s[1] / 100, s[3] / 100, s[4] / 100, curve.mode == TailEnvelope::Mode::Natural },
                Buffer<float>(impulse.getWritePointer(0), frames),
                Buffer<float>(impulse.getWritePointer(1), frames), (unsigned) s[2]);
        tail.meshSnapshot().apply(impulse, rate.load());
        curve.apply(impulse);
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
    TailState tail;
    Settings last {};
    int edit {};
    bool analyzed {};

    PreparedSlots<std::unique_ptr<Response>> slots;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Reverb(); }
