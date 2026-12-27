#include <Audio/CycleDsp/ReverbKernel.h>

#include "Processor.h"

namespace Effects {

class Reverb final : public Processor, private Thread {
public:
    Reverb() :
            Processor("Stereo convolution", 3, {
                { "length", "Length", "s", 0.1f, 6, 2, 0.01f },
                { "room", "Room", "%", 0, 100, 45 },
                { "noise", "Noise seed", "", 0, 999, 0, 1 },
                { "damping", "Damping", "%", 0, 100, 30 },
                { "highPass", "Low cut", "%", 0, 100, 20 },
                { "early", "Early", "dB", -48, 12, 0 },
                { "body", "Body", "dB", -48, 18, 0 },
                { "tail", "Tail", "dB", -48, 24, 0 },
                { "mix", "Mix", "%", 0, 100, 30 }
            })
        ,   Thread("Impulse designer") {}

    ~Reverb() override { stopThread(-1); }

    double getTailLengthSeconds() const override { return value(0) + 256 / rate.load(); }

    void prepareToPlay(double hz, int frames) override {
        stopThread(-1);
        ready = false;
        rate = hz;
        dry.setSize(2, frames);
        last = settings();
        build(last);
        install();
        convolution.prepare({ hz, (uint32) frames, 2 });
        reset();
        startThread();
    }

    void releaseResources() override { stopThread(-1); }
    void reset() override { convolution.reset(); }

    void process(AudioBuffer<float>& audio) override {
        if (ready.load()) {
            install();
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

    void draw(const Plot& plot) override {
        const auto a = plot.area;
        const ScopedLock lock(previewLock);
        const float centre = a.getCentreY();
        for (int i = 0; i < 560; ++i) {
            const float amount = peaks[i];
            plot.g.setColour(plot.accent(amount));
            const float extent = amount * a.getHeight() * 0.5f;
            plot.g.drawVerticalLine((int) a.getX() + i, centre - extent, centre + extent);
        }
        for (int i = 0; i <= 4; ++i) {
            const float x = a.getX() + i * a.getWidth() / 4;
            plot.g.setColour(Colour(0x445a6975));
            plot.g.drawVerticalLine((int) x, a.getY(), a.getBottom());
            plot.label(String(duration * i / 4, 2) + " s", x, a.getBottom() + 17);
        }
    }

    int revision() const override { return generation.load(); }

private:
    using Settings = std::array<float, 8>;

    Settings settings() const {
        return { value(0), value(1), value(2), value(3), value(4), value(5), value(6), value(7) };
    }

    void run() override {
        while (!threadShouldExit()) {
            auto next = settings();
            if (!ready.load() && next != last) {
                build(next);
                last = next;
                ready.store(true);
            }
            wait(60);
        }
    }

    void build(const Settings& s) {
        const int frames = 256 * (int) std::ceil(rate.load() * s[0] / 256);
        impulse.setSize(2, frames);
        CycleDsp::buildReverbKernel({ s[1] / 100, s[3] / 100, s[4] / 100 },
                Buffer<float>(impulse.getWritePointer(0), frames),
                Buffer<float>(impulse.getWritePointer(1), frames), (unsigned) s[2]);
        const int split = frames / 4;
        const float early = Decibels::decibelsToGain(s[5]);
        const float body = Decibels::decibelsToGain(s[6]);
        const float tail = Decibels::decibelsToGain(s[7]);
        impulse.applyGainRamp(0, split, early, body);
        impulse.applyGainRamp(split, frames - split, body, tail);
        const float peak = jmax(1.e-8f, impulse.getMagnitude(0, frames));
        const ScopedLock lock(previewLock);
        for (int i = 0; i < 560; ++i) {
            const int start = i * frames / 560;
            peaks[i] = impulse.getMagnitude(start, (i + 1) * frames / 560 - start) / peak;
        }
        duration = s[0];
        ++generation;
    }

    void install() {
        using Conv = dsp::Convolution;
        convolution.loadImpulseResponse(std::move(impulse), rate.load(), Conv::Stereo::yes,
                Conv::Trim::no, Conv::Normalise::yes);
        ready.store(false);
    }

    std::atomic<double> rate { 48000 };
    dsp::Convolution convolution { dsp::Convolution::NonUniform { 512 } };
    AudioBuffer<float> dry;
    AudioBuffer<float> impulse;
    Settings last {};
    std::atomic<bool> ready {};
    CriticalSection previewLock;
    std::array<float, 560> peaks {};
    float duration {};
    std::atomic<int> generation {};
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Reverb(); }
