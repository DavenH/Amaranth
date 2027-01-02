#include <Algo/Oversampler.h>

#include "DistortionModel.h"
#include "Audio/PreparedSlots.h"

namespace Effects {

class Distortion final : public Processor, private Thread {
    static constexpr int factor = 8;
    enum Parameter { PreGain, Length, Wet, Offset, Balance, HighPass, Output, Shape, IR, First, Auto };

public:
    Distortion() :
            Processor(7, {
                { "drive", "Pre-gain", "dB", 0, 36, 7 },
                { "length", "Impulse length", "smp", 0, 7, 0, 1, 1, false, DistortionModel::lengths(), "Length",
                        "Set the impulse length in samples. Imported audio is trimmed or padded to fit." },
                { "mix", "Wet mix", "%", 0, 100, 80 },
                { "bias", "Input offset", "%", -50, 50, 0, 0.1f, 1, false, {}, "Bias",
                        "Shift the signal along the waveshaper curve before distortion." },
                { "symmetry", "Half-cycle balance", "%", -90, 90, 0, 0.1f, 1, false, {}, "Asymmetry",
                        "Positive values drive the positive half of the wave harder. Negative values reverse the effect." },
                { "cut", "IR high-pass", "Hz", 0, 2000, 0, 1, 0.45f, false, {}, "High-pass",
                        "Filter bass out of the impulse response. Set to zero to bypass the filter." },
                { "output", "Output gain", "dB", -36, 12, 0, 0.1f, 1, false, {}, "Gain",
                        "Set the final level after blending the dry and processed signals." },
                { "shape", "Shaper", "", 0, 1, 1, 1, 1, true },
                { "ir", "Impulse", "", 0, 1, 1, 1, 1, true },
                { "first", "IR first", "", 0, 1, 0, 1, 1, true, { "Shaper first", "IR first" } },
                { "auto", "Auto gain", "", 0, 1, 1, 1, 1, true }
            }, { { "Waveshaper", 3, 4, "shape" }, { "Impulse", 2, 2, "ir" }, { "Output", 2 } })
        ,   Thread("Distortion curves") {
        presets();
    }

    ~Distortion() override { stopThread(-1); }

    double getTailLengthSeconds() const override { return 2.1; }

    int dialPosition(int index) const override {
        // Keep waveshaping on the left and impulse controls on the right.
        constexpr int positions[] { 0, 3, 5, 1, 2, 4, 6 };
        return positions[index];
    }

    int editorWidth() const override { return 1020; }
    int plotHeight() const override { return stageHeaderHeight + 368; }
    int revision() const override { return curves.edits.load(); }

    std::unique_ptr<Component> createOverlay(Component& editor) override {
        return createDistortionEditor(*this, curves, editor);
    }

    void prepareToPlay(double hz, int frames) override {
        stopThread(-1);
        const dsp::ProcessSpec spec { hz, (uint32) frames, 2 };
        // Channels run sequentially. Only the filter histories need separate storage.
        scratch.setSize(2, frames * factor);
        for (auto& channel : oversampling) {
            channel.setMemoryBuffer(Buffer<float>(scratch, 1));
            channel.setOversampleFactor(factor);
        }
        const int latency = oversampling.front().getLatencySamples();
        prepareLatency(hz, frames, latency);
        dry.prepare(spec);
        dry.setWetLatency((float) latency);
        bypass.prepare(spec);
        bypass.setDelay((float) latency);
        dc.prepare(spec);
        dc.setType(dsp::StateVariableTPTFilterType::highpass);
        dc.setCutoffFrequency(12);
        tables.reset();
        impulses.reset();
        edit = revision();
        previous = curves.snapshot();
        previous.transfer(tables.current());
        cut = value(HighPass);
        length = DistortionModel::samples((int) value(Length));
        previous.impulse(impulses.current(), length, cut);
        install();
        convolution.prepare(spec);
        reset();
        startThread();
    }

    void releaseResources() override { stopThread(-1); }

    void reset() override {
        Processor::reset();
        curves.input.clear();
        convolution.reset();
        for (auto& channel : oversampling) {
            channel.resetDelayLine();
        }
        bypass.reset();
        dc.reset();
        dry.setWetMixProportion(value(Wet) * 0.01f);
        dry.reset();
    }

private:
    void presets() {
        DistortionModel model;
        program("Default", {}, { model.save() });
        model.shape = { { 0, 0 }, { 0.35f, 0.46f }, { 0.73f, 0.87f, 0.3f }, { 1, 0.96f } };
        program("Tape Warmth", { {"drive", 5}, {"mix", 65}, {"ir", 0} }, { model.save() });
        model.shape = { { 0, 0 }, { 0.21f, 0.45f }, { 0.57f, 0.83f }, { 1, 0.96f } };
        program("Tube Preamp", { {"drive", 9}, {"bias", 12}, {"symmetry", 18}, {"mix", 78}, {"output", 1.5f} }, { model.save() });
        model.shape = { { 0, 0 }, { 0.55f, 0.69f }, { 0.86f, 0.95f }, { 1, 1 } };
        program("Console Drive", { {"drive", 7}, {"bias", -6}, {"ir", 0}, {"mix", 90} }, { model.save() });
        model.shape = { { 0, 0 }, { 0.13f, 0.66f }, { 0.41f, 0.95f }, { 1, 0.83f } };
        model.body = { { 0, 1 }, { 0.06f, 0.64f }, { 0.15f, 0.1f }, { 0.42f, -0.055f }, { 1, 0 } };
        program("Bass Growl", { {"drive", 15}, {"first", 1}, {"symmetry", 27}, {"mix", 55}, {"output", -2.5f} }, { model.save() });
        model.body = { { 0, 0.65f }, { 0.04f, 1 }, { 0.11f, -0.65f }, { 0.19f, 0.34f },
                { 0.28f, -0.23f }, { 0.43f, 0.1f }, { 0.64f, -0.05f }, { 1, 0 } };
        program("Guitar Cabinet", { {"drive", 20}, {"bias", 3}, {"cut", 85}, {"mix", 100},
                {"output", 1} }, { model.save() });
        model.shape = { { 0, 0 }, { 0.04f, 0.9f, 1 }, { 0.13f, 1 }, { 1, 1 } };
        program("Fuzz", { {"drive", 24}, {"symmetry", -33}, {"mix", 92}, {"output", -4}, {"ir", 0} }, { model.save() });
        model.shape = { { 0, 0 }, { 0.2f, 1, 0.9f }, { 0.45f, 0 }, { 0.7f, 0.86f }, { 1, 0.12f } };
        program("Wavefolder", { {"drive", 10}, {"mix", 85}, {"output", -3}, {"ir", 0} }, { model.save() });
        program("Broken Speaker", { {"drive", 14}, {"bias", -22}, {"cut", 470}, {"mix", 80},
                {"output", 6} }, { model.save() });
        program("Neutral", { {"shape", 0}, {"ir", 0}, {"drive", 0}, {"mix", 100} }, { DistortionModel().save() });
    }

    void appendState(ValueTree& tree) const override {
        tree.appendChild(curves.snapshot().save(), nullptr);
    }

    void restoreState(ValueTree& tree) override {
        auto saved = tree.getChildWithName("Distortion");
        curves.replace(DistortionModel::load(saved));
        tree.removeChild(saved, nullptr);
    }

    void run() override {
        while (!threadShouldExit()) {
            const int next = revision();
            const float frequency = value(HighPass);
            const int samples = DistortionModel::samples((int) value(Length));
            const bool filterChanged = samples != length || frequency != cut;
            if (next != edit || filterChanged) {
                auto model = curves.snapshot();
                if (model.shape != previous.shape) {
                    model.transfer(tables.next());
                    tables.publish();
                }
                if (filterChanged || model.body != previous.body || model.imported != previous.imported
                        || model.modelled != previous.modelled || model.gain.points != previous.gain.points) {
                    model.impulse(impulses.next(), samples, frequency);
                    length = samples;
                    impulses.publish();
                }
                previous = std::move(model);
                edit = next;
                cut = frequency;
            }
            wait(20);
        }
    }

    void install() {
        auto& ir = impulses.current();
        using Conv = dsp::Convolution;
        convolution.loadImpulseResponse(std::move(ir.audio), ir.rate, Conv::Stereo::no,
                Conv::Trim::no, Conv::Normalise::no);
    }

    void shape(dsp::AudioBlock<float>& block) {
        dsp::ProcessContextReplacing<float> context(block);
        if (value(Shape) == 0) {
            bypass.process(context);
            return;
        }
        const float drive = Decibels::decibelsToGain(value(PreGain));
        const float bias = value(Offset) * 0.01f;
        const float asymmetry = value(Balance) * 0.01f;
        const auto& table = tables.current();
        const float centre = table.lookup(0.5f + 0.5f * bias);
        // Match the two polarities at a -12 dB reference level, limiting makeup on folded curves.
        const float positive = table.lookup(0.5f + 0.5f * bias + 0.125f * drive * (1 + asymmetry)) - centre;
        const float negative = table.lookup(0.5f + 0.5f * bias - 0.125f * drive * (1 - asymmetry)) - centre;
        const float gain = value(Auto) ? 0.5f / jmax(0.5f, std::abs(positive) + std::abs(negative)) : 1.f;
        for (int ch = 0; ch < 2; ++ch) {
            Buffer<float> samples(block.getChannelPointer(ch), (int) block.getNumSamples());
            oversampling[ch].startOversamplingBlock(samples);
            if (asymmetry != 0) {
                auto magnitude = Buffer<float>(scratch, 0).withSize(samples.size());
                FloatVectorOperations::abs(magnitude.get(), samples.get(), samples.size());
                samples.addProduct(magnitude, asymmetry);
            }
            samples.mul(drive).add(bias);
            curves.input.measure(samples);
            table.process(samples, 1, 1);
            samples.add(-centre).mul(gain);
            oversampling[ch].stopOversamplingBlock();
        }
        dc.process(context);
    }

    void process(AudioBuffer<float>& audio) override {
        tables.consume();
        if (impulses.consume()) {
            install();
        }
        dsp::AudioBlock<float> block(audio);
        dry.setWetMixProportion(value(Wet) * 0.01f);
        dry.pushDrySamples(block);
        const bool first = value(First) != 0;
        if (!first) {
            shape(block);
        }
        if (value(IR)) {
            convolution.process(dsp::ProcessContextReplacing<float>(block));
        }
        if (first) {
            shape(block);
        }
        dry.mixWetSamples(block);
        audio.applyGain(Decibels::decibelsToGain(value(Output)));
    }

    DistortionState curves;
    Amaranth::PreparedSlots<WaveshaperTransfer> tables;
    Amaranth::PreparedSlots<Impulse> impulses;
    DistortionModel previous;
    int edit {};
    int length {};
    float cut {};
    dsp::Convolution convolution;
    std::array<Oversampler, 2> oversampling;
    dsp::DelayLine<float, dsp::DelayLineInterpolationTypes::None> bypass { 512 };
    dsp::DryWetMixer<float> dry { 512 };
    dsp::StateVariableTPTFilter<float> dc;
    AudioBuffer<float> scratch;
};

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Effects::Distortion(); }
