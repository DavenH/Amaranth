#include <Audio/CycleDsp/ReverbKernel.h>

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
        ,   Thread("Impulse designer") {}

    ~Reverb() override { stopThread(-1); }

    double getTailLengthSeconds() const override { return value(0) + 256 / rate.load(); }

    void prepareToPlay(double hz, int frames) override {
        stopThread(-1);
        reading = 0;
        writing = 1;
        published = 2;
        rate = hz;
        dry.setSize(2, frames);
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
    void reset() override { convolution.reset(); }

    void process(AudioBuffer<float>& audio) override {
        if (published.load() & ready) {
            reading = published.exchange(reading) & ~ready;
            install(slots[reading]);
        }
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
    int plotHeight() const override { return 270; }

    std::unique_ptr<Component> createOverlay(Component& editor) override {
        return createTailEditor(*this, tail, editor);
    }

private:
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
