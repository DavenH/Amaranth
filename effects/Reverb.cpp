#include <Audio/CycleDsp/ReverbKernel.h>

#include <ReverbAssets.h>

#include "TailEditor.h"

namespace Effects {

class Reverb final : public Processor, private Thread {
public:
    Reverb() :
            Processor(3, {
                { "length", "Length", "s", 0.1f, 6, 2, 0.01f },
                { "room", "Room", "%", 0, 100, 45 },
                { "noise", "Noise seed", "", 0, 999, 0, 1 },
                { "damping", "Damping", "%", 0, 100, 30 },
                { "highPass", "Low cut", "%", 0, 100, 20 },
                { "early", "Early", "dB", -48, 12, 0 },
                { "body", "Body", "dB", -48, 18, -10 },
                { "tail", "Tail", "dB", -48, 24, -40 },
                { "mix", "Mix", "%", 0, 100, 30 }
            })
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
        reading = 0;
        writing = 1;
        published = 2;
        rate = hz;
        dry.setSize(2, frames);
        preparePing(hz);
        last = settings();
        edit = tail.edits.load();
        build(slots[reading], last);
        install(slots[reading]);
        analyzed = false;
        convolution.prepare({ hz, (uint32) frames, 2 });
        reset();
        startThread();
    }

    void releaseResources() override { stopThread(-1); }
    void reset() override {
        convolution.reset();
        pingOffset = ping.getNumSamples();
        tail.audition = false;
        pingReady = false;
        settleFrames = 0;
    }

    void process(AudioBuffer<float>& audio) override {
        const bool trigger = pingReady.exchange(false);
        if (published.load() & ready) {
            reading = published.exchange(reading) & ~ready;
            install(slots[reading]);
            // Allow JUCE's asynchronous IR swap and 50 ms transition to start.
            settleFrames = roundToInt(rate.load() * 0.05);
        }
        addPing(audio, trigger);
        const int count = audio.getNumSamples();
        for (int c = 0; c < 2; ++c) {
            dry.copyFrom(c, 0, audio, c, 0, count);
        }
        dsp::AudioBlock<float> block(audio);
        convolution.process(dsp::ProcessContextReplacing<float>(block));
        const float mix = value(8) / 100;
        audio.applyGain(mix);
        for (int c = 0; c < 2; ++c) {
            audio.addFrom(c, 0, dry, c, 0, count, 1 - mix);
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
                auto& impulse = slots[writing];
                build(impulse, next);
                if (show) {
                    tail.publish(Amaranth::SignalPreview::render(impulse, rate.load(), 1200, 200));
                }
                analyzed = show;
                if (changed) {
                    last = next;
                    edit = revision;
                    writing = published.exchange(writing | ready) & ~ready;
                }
            }
            if (audition) {
                pingReady = true;
            }
            wait(45);
        }
    }

    void build(AudioBuffer<float>& impulse, const Settings& s) {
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

    void install(AudioBuffer<float>& impulse) {
        using Conv = dsp::Convolution;
        convolution.loadImpulseResponse(std::move(impulse), rate.load(), Conv::Stereo::yes,
                Conv::Trim::no, Conv::Normalise::yes);
    }

    std::atomic<double> rate { 48000 };
    dsp::Convolution convolution { dsp::Convolution::NonUniform { 512 } };
    AudioBuffer<float> dry;
    AudioBuffer<float> ping;
    std::atomic<bool> pingReady {};
    int settleFrames {};
    int pingOffset {};
    TailState tail;
    Settings last {};
    int edit {};
    bool analyzed {};

    // Worker and callback each own a slot. Exchange the third so edits can
    // replace an unconsumed kernel while the host transport is stopped.
    static constexpr int ready = 4;
    AudioBuffer<float> slots[3];
    int reading {};
    int writing { 1 };
    std::atomic<int> published { 2 };
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Reverb(); }
