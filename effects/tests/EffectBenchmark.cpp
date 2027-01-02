#include "../Processor.h"

#include <chrono>
#include <fstream>

using namespace Effects;
using Clock = std::chrono::steady_clock;

static double micros(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

static void report(const String& name, std::vector<double>& times) {
    std::sort(times.begin(), times.end());
    std::cout << name << " n=" << times.size() << " median_us=" << times[times.size() / 2]
              << " p95_us=" << times[times.size() * 95 / 100] << " max_us=" << times.back() << std::endl;
}

static void measureAudio(Processor& effect, int frames, std::ofstream& reference) {
    effect.setRateAndBufferSizeDetails(48000, frames);
    effect.prepareToPlay(48000, frames);
    AudioBuffer<float> input(2, 32768), block(2, frames);
    Random random(1234);
    for (int i = 0; i < input.getNumSamples(); ++i) {
        const float x = 0.4f * std::sin(0.03f * i) + 0.2f * random.nextFloat() - 0.1f;
        input.setSample(0, i, i % 4096 == 0 ? 1.f : x);
        input.setSample(1, i, -0.5f * x);
    }
    MidiBuffer midi;
    for (bool quiet : { false, true }) {
        if (quiet) {
            input.clear();
        }
        std::vector<double> times;
        times.reserve(2048);
        for (int i = -256; i < 2048; ++i) {
            for (int ch = 0; ch < 2; ++ch) {
                block.copyFrom(ch, 0, input, ch, ((i + 256) * frames) % 32768, frames);
            }
            const auto start = Clock::now();
            effect.processBlock(block, midi);
            const auto elapsed = micros(start);
            if (i >= 0) {
                times.push_back(elapsed);
            }
            if (reference.is_open() && i >= -1 && i < 256) {
                for (int ch = 0; ch < 2; ++ch) {
                    reference.write((const char*) block.getReadPointer(ch), frames * sizeof(float));
                }
            }
        }
        report(String(quiet ? "quiet-" : "active-") + String(frames), times);
    }
}

static void measurePaint(Component& editor, String name, Rectangle<int> clip, RangedAudioParameter* param = nullptr) {
    Image canvas(Image::ARGB, editor.getWidth(), editor.getHeight(), true, SoftwareImageType());
    std::vector<double> times;
    for (int i = -10; i < 100; ++i) {
        if (param != nullptr) {
            param->setValueNotifyingHost((float) ((i + 10) % 50) / 50);
        }
        Graphics g(canvas);
        g.reduceClipRegion(clip);
        const auto start = Clock::now();
        editor.paintEntireComponent(g, false);
        const auto elapsed = micros(start);
        if (i >= 0) {
            times.push_back(elapsed);
        }
    }
    report(name, times);
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*plugin);
    effect.setCurrentProgram(2);
    std::cout << effect.getName() << "  " << effect.presetTitle() << std::endl;
    std::ofstream reference;
    if (argc > 1) {
        reference.open(argv[1], std::ios::binary);
    }
    for (int frames : { 64, 256, 512 }) {
        measureAudio(effect, frames, reference);
        effect.releaseResources();
    }
    effect.prepareToPlay(48000, 512);
    {
        std::unique_ptr<AudioProcessorEditor> editor(effect.createEditor());
        editor->setVisible(true);
        Thread::sleep(250);
        auto bounds = editor->getLocalBounds();
        measurePaint(*editor, "full", bounds);
        measurePaint(*editor, "meter", editor->findChildWithID("outputMeter")->getBounds());
        if (auto* cutoff = effect.state.getParameter("cut")) {
            auto right = bounds.removeFromRight(bounds.getWidth() / 2);
            for (int index : { 0, 7 }) {
                effect.state.getParameter("length")->setValueNotifyingHost(index / 7.f);
                measurePaint(*editor, "cut-" + String(128 << index), right, cutoff);
            }
        }
    }
    effect.releaseResources();
}
