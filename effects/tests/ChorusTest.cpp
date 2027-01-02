#include "../ChorusEngine.h"
#include "../Processor.h"

using namespace juce;

static void render(AudioProcessor& effect, AudioBuffer<float>& audio, int blockSize, double rate) {
    effect.setRateAndBufferSizeDetails(rate, blockSize);
    effect.prepareToPlay(rate, blockSize);
    MidiBuffer midi;
    effect.processBlock(audio, midi);
    effect.releaseResources();
}

static bool checkWidth(Effects::Processor& effect, double rate, float feedback) {
    const int count = (int) rate;
    AudioBuffer<float> input(2, count);
    Random random(134);
    for (int i = 0; i < count; ++i) {
        const float sample = random.nextFloat() - 0.5f;
        input.setSample(0, i, sample);
        input.setSample(1, i, sample);
    }
    effect.setCurrentProgram(2); // Pure Width
    effect.state.getParameter("feedback")->setValueNotifyingHost(feedback);
    auto a = input;
    auto b = input;
    render(effect, a, 511, rate);
    render(effect, b, 64, rate);
    for (int i = 0; i < count; ++i) {
        const float mono = (a.getSample(0, i) + a.getSample(1, i)) * 0.5f;
        if (std::abs(mono - input.getSample(0, i)) > 1.e-6f) {
            return false;
        }
    }
    for (int c = 0; c < 2; ++c) {
        a.addFrom(c, 0, b, c, 0, count, -1);
        b.addFrom(c, 0, input, c, 0, count, -1);
    }
    if (a.getMagnitude(0, count) > 1.e-6f || b.getRMSLevel(0, 0, count) < 0.04f) {
        return false;
    }
    effect.setCurrentProgram(0);
    a = input;
    render(effect, a, 127, rate);
    a.addFrom(0, 0, a, 1, 0, count);
    a.addFrom(0, 0, input, 0, 0, count, -2);
    return a.getRMSLevel(0, 0, count) > 0.01f;
}

static bool checkPartitions(Effects::Processor& effect, double rate) {
    effect.setCurrentProgram(0);
    for (auto id : { "rate", "depth", "detune", "voices", "feedback", "level" }) {
        effect.state.getParameter(id)->setValueNotifyingHost(1);
    }
    constexpr int sizes[] { 1, 31, 511, 7, 2049, 8192, 17, 32, 65 };
    const int frames = (int) (2 * rate);
    AudioBuffer<float> fixed(2, frames);
    Random random(707);
    for (int i = 0; i < frames; ++i) {
        fixed.setSample(0, i, random.nextFloat() - 0.5f);
        fixed.setSample(1, i, random.nextFloat() - 0.5f);
    }
    auto irregular = fixed;
    render(effect, fixed, 64, rate);
    effect.setRateAndBufferSizeDetails(rate, 8192);
    effect.prepareToPlay(rate, 8192);
    MidiBuffer midi;
    int index = 0;
    for (int pos = 0; pos < frames;) {
        const int count = jmin(sizes[index++ % std::size(sizes)], frames - pos);
        AudioBuffer<float> block(irregular.getArrayOfWritePointers(), 2, pos, count);
        effect.processBlock(block, midi);
        pos += count;
    }
    effect.releaseResources();
    for (int ch = 0; ch < 2; ++ch) {
        if (!std::equal(fixed.getReadPointer(ch), fixed.getReadPointer(ch) + frames,
                irregular.getReadPointer(ch))) {
            return false;
        }
    }
    return true;
}

// Check the motion itself, independent of feedback and the wet/dry mix.
static bool checkDetune() {
    Effects::ChorusEngine engine;
    for (int i = 0; i < Effects::ChorusEngine::maxTaps; i += 4) {
        for (int ch : { 0, 1 }) {
            float peak = 0;
            const int voice = i + ch;
            const float centreSum = engine.delayMs(voice, 0, 0, 0, 0) + engine.delayMs(voice + 2, 0, 0, 0, 0);
            float last = engine.delayMs(voice, 0, 0, 0, 8);
            for (int n = 1; n <= 4000; ++n) {
                const double t = n * 0.001;
                const float lag = engine.delayMs(voice, 0, 0, t, 8);
                const float other = engine.delayMs(voice + 2, 0, 0, t, 8);
                if (std::abs(lag + other - centreSum) > 1.e-5f
                        || jmin(lag, other) <= 4.f || jmax(lag, other) >= 28.f) {
                    return false;
                }
                peak = jmax(peak, std::abs(lag - last));
                last = lag;
            }
            if (std::abs(1200 * std::log2(1 + peak) - 8 * (i / 4 + 1)) > 0.3) {
                return false;
            }
        }
    }
    return true;
}

// A fixed tap repeats the same 1 kHz waveform one second later.
// Moving taps should audibly detune it, and reset should reproduce it.
static bool checkMotion(Effects::Processor& effect) {
    effect.setCurrentProgram(0);
    effect.state.getParameter("protect")->setValueNotifyingHost(0);
    effect.setRateAndBufferSizeDetails(48000, 257);
    effect.prepareToPlay(48000, 257);
    auto tone = [&] {
        AudioBuffer<float> audio(2, 72000);
        for (int i = 0; i < audio.getNumSamples(); ++i) {
            const float sample = std::sin(MathConstants<float>::twoPi * (i % 48) / 48);
            audio.setSample(0, i, sample);
            audio.setSample(1, i, sample);
        }
        MidiBuffer midi;
        effect.processBlock(audio, midi);
        return audio;
    };
    auto difference = [](AudioBuffer<float> audio) {
        audio.addFrom(0, 6000, audio, 0, 54000, 18000, -1);
        return audio.getRMSLevel(0, 6000, 18000);
    };
    auto moving = tone();
    effect.reset();
    auto replay = tone();
    replay.addFrom(0, 0, moving, 0, 0, moving.getNumSamples(), -1);
    effect.state.getParameter("depth")->setValueNotifyingHost(0);
    effect.reset();
    const auto fixed = tone();
    effect.releaseResources();
    return replay.getMagnitude(0, 0, replay.getNumSamples()) < 1.e-6f
            && difference(moving) > 0.05f && difference(fixed) < 1.e-5f;
}

static float attackReturn(Effects::Processor& effect, float protect) {
    effect.state.getParameter("protect")->setValueNotifyingHost(protect);
    AudioBuffer<float> audio(2, 4800);
    audio.clear();
    audio.setSample(0, 0, 1);
    render(effect, audio, 128, 48000);
    if (audio.getSample(0, 0) != 1 || audio.getMagnitude(2000, 2800) > 1.e-6f) {
        return -1;
    }
    return audio.getMagnitude(1, 1999);
}

static bool checkFeedback(Effects::Processor& effect, double rate) {
    effect.setCurrentProgram(0);
    effect.state.getParameter("depth")->setValueNotifyingHost(0);
    effect.state.getParameter("protect")->setValueNotifyingHost(0);
    effect.state.getParameter("body")->setValueNotifyingHost(1);
    effect.state.getParameter("feedback")->setValueNotifyingHost(1);
    const int tail = roundToInt(rate * effect.getTailLengthSeconds());
    auto impulse = [&](float damping) {
        effect.state.getParameter("damping")->setValueNotifyingHost(damping);
        AudioBuffer<float> audio(2, tail + 4096);
        audio.clear();
        audio.setSample(0, 0, 1);
        render(effect, audio, 257, rate);
        return audio;
    };
    const auto bright = impulse(1);
    const auto dark = impulse(0);
    // With Center level at unity there is no direct crosstalk. The first
    // crossing from left to right travels through 9.5 and 14.25 ms taps.
    const int start = roundToInt(rate * 0.023);
    const int width = roundToInt(rate * 0.002);
    const float first = bright.getMagnitude(1, start, width);
    return bright.getMagnitude(1, 0, start) < 1.e-6f && first > 0.02f
            && dark.getMagnitude(1, start, width) < first * 0.5f
            && bright.getMagnitude(0, roundToInt(rate * 0.05), roundToInt(rate * 0.08)) > 1.e-4f
            && bright.getMagnitude(tail, 4096) < 1.e-5f && dark.getMagnitude(tail, 4096) < 1.e-5f;
}

static bool checkVoiceCount(Effects::Processor& effect, Component& editor) {
    auto* parameter = effect.state.getParameter("voices");
    for (int count : { 2, 4, 6, 8 }) {
        auto* segment = dynamic_cast<Button*>(editor.getComponentAt(220 + (count / 2 - 1) * 38 + 19, 22));
        if (!segment || segment->getButtonText() != String(count)) {
            return false;
        }
        segment->onClick();
        if (parameter->getCurrentValueAsText() != String(count)) {
            return false;
        }
        // With no feedback or drift, each delay produces a distinct arrival.
        AudioBuffer<float> impulse(2, 2048);
        impulse.clear();
        for (int ch = 0; ch < 2; ++ch) {
            impulse.setSample(ch, 0, 1);
        }
        render(effect, impulse, 127, 48000);
        for (int ch = 0; ch < 2; ++ch) {
            int arrivals = 0;
            for (int i = 1; i < impulse.getNumSamples(); ++i) {
                if (impulse.getSample(ch, i) > 0.06f) {
                    ++arrivals;
                    i += 16;
                }
            }
            if (arrivals != count) {
                return false;
            }
        }
    }
    return true;
}

static bool checkFeedbackSwitch() {
    Effects::ChorusEngine engine, continuous;
    engine.prepare(48000, 127);
    continuous.prepare(48000, 127);
    Effects::ChorusSettings settings { 0.3f, 2, 5, 160, 0.5f, 0.3f, 0.7f, 0, 4200, 4 };
    Random random(620);
    for (int block = 0; block < 160; ++block) {
        AudioBuffer<float> input(2, 127);
        for (int ch : { 0, 1 }) {
            for (int i = 0; i < 127; ++i) {
                input.setSample(ch, i, random.nextFloat() - 0.5f);
            }
        }
        auto reference = input;
        settings.feedback = (block / 40) % 2 ? 0.65f : 0.f;
        engine.process(input, settings);
        // An inaudible nonzero return keeps independent delay histories.
        settings.feedback = jmax(settings.feedback, 1.e-20f);
        continuous.process(reference, settings);
        for (int ch : { 0, 1 }) {
            input.addFrom(ch, 0, reference, ch, 0, 127, -1.f);
        }
        if (input.getMagnitude(0, 127) > 1.e-6f) {
            return false;
        }
    }
    return true;
}

static bool checkLiveSwitch(Effects::Processor& effect, int program) {
    constexpr int frames = 12000;
    constexpr int edit = 8192;
    AudioBuffer<float> input(2, frames);
    Random random(803);
    for (int i = 0; i < frames; ++i) {
        input.setSample(0, i, random.nextFloat() - 0.5f);
        input.setSample(1, i, random.nextFloat() - 0.5f);
    }
    effect.setCurrentProgram(program);
    auto* count = effect.state.getParameter("voices");
    auto two = input;
    auto eight = input;
    count->setValueNotifyingHost(0);
    render(effect, two, 257, 48000);
    count->setValueNotifyingHost(1);
    render(effect, eight, 257, 48000);

    effect.prepareToPlay(48000, 257);
    MidiBuffer midi;
    AudioBuffer<float> before(input.getArrayOfWritePointers(), 2, edit);
    AudioBuffer<float> after(input.getArrayOfWritePointers(), 2, edit, frames - edit);
    count->setValueNotifyingHost(0);
    effect.processBlock(before, midi);
    count->setValueNotifyingHost(1);
    effect.processBlock(after, midi);
    effect.releaseResources();
    for (int ch = 0; ch < 2; ++ch) {
        for (int i = edit; i < frames; ++i) {
            const float fade = jmin(1.f, (i - edit + 1) / 1920.f); // 40 ms
            const float expected = jmap(fade, two.getSample(ch, i), eight.getSample(ch, i));
            if (std::abs(expected - input.getSample(ch, i)) > 0.0001f) {
                return false;
            }
        }
    }
    return true;
}

static void drag(Component& target, Point<float> delta, int modifiers = 0) {
    const auto start = target.getLocalBounds().toFloat().getCentre();
    const auto end = start + delta;
    auto gesture = [&](Point<float> point, int buttons) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys(buttons | modifiers),
                1, 0, 0, 0, 0, &target, &target, Time(100), start, Time(0), 1, point != start);
    };
    target.mouseDown(gesture(start, ModifierKeys::leftButtonModifier));
    target.mouseDrag(gesture(end, ModifierKeys::leftButtonModifier));
    target.mouseUp(gesture(end, 0));
}

static bool checkDial(Effects::Processor& effect, Component& editor) {
    const int y = editor.getHeight() - 39;
    const String names[] { "Rate", "Depth", "Detune", "Low cut", "Ducking", "Feedback",
            "Damping", "Center level", "Wet level" };
    const int centres[] { 56, 132, 208, 310, 386, 489, 565, 642, 718 };
    Slider* knobs[9] {};
    for (int i = 0; i < 9; ++i) {
        auto* current = dynamic_cast<Slider*>(editor.getComponentAt(centres[i], y));
        if (!current || current->getName() != names[i] || current->getSliderStyle() != Slider::RotaryVerticalDrag) {
            return false;
        }
        if (i > 0) {
            const bool startsGroup = i == 3 || i == 5 || i == 7;
            const bool gap = current->getX() > knobs[i - 1]->getRight();
            const auto colour = Slider::rotarySliderFillColourId;
            const bool newAccent = current->findColour(colour) != knobs[i - 1]->findColour(colour);
            if (gap != startsGroup || newAccent != startsGroup) {
                return false;
            }
        }
        knobs[i] = current;
    }
    auto* dial = knobs[2];
    auto* damping = knobs[6];
    if (!damping->getTooltip().contains("Feedback")) {
        return false;
    }
    auto* wet = effect.state.getParameter("level");
    const float wetBefore = wet->getValue();
    drag(*damping, { 0, -120 });
    if (effect.state.getParameter("damping")->getValue() != 1
            || wet->getValue() != wetBefore) {
        return false;
    }
    auto* detune = effect.state.getParameter("detune");
    const float initial = detune->getValue();
    drag(*dial, { 0, 30 });
    const float ordinary = detune->getValue();
    drag(*dial, { 0, 30 }, ModifierKeys::shiftModifier);
    return std::abs(initial - ordinary - 0.25f) < 0.001f
            && std::abs(ordinary - detune->getValue() - 0.025f) < 0.001f;
}

static bool checkGesture(Effects::Processor& effect, Component& editor) {
    auto* graph = editor.getComponentAt(320, 150);
    if (!graph || graph->getX() != editor.getWidth() - graph->getRight()) {
        return false;
    }
    // The grouping headers and gaps must not start a rate/depth gesture.
    if (editor.getComponentAt(208, editor.getHeight() - 94) == graph
            || editor.getComponentAt(260, editor.getHeight() - 39) == graph) {
        return false;
    }
    auto* rate = effect.state.getParameter("rate");
    auto* depth = effect.state.getParameter("depth");
    const float before = rate->getValue();
    const float initial = depth->getValue();
    drag(*graph, { 60, 30 });
    return std::abs(rate->getValue() - before - 0.2f) < 0.01f
            && std::abs(depth->getValue() - initial + 0.2f) < 0.01f;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> owner(createPluginFilter());
    auto& effect = static_cast<Effects::Processor&>(*owner);
    for (double rate : { 44100., 48000., 96000. }) {
        if (!checkPartitions(effect, rate)) {
            return 9;
        }
        if (!checkFeedback(effect, rate)) {
            return 6;
        }
        if (!checkWidth(effect, rate, 0) || !checkWidth(effect, rate, 1)) {
            return 1;
        }
    }
    if (!checkDetune()) {
        return 10;
    }
    if (!checkMotion(effect)) {
        return 5;
    }
    effect.setCurrentProgram(0);
    const float open = attackReturn(effect, 0);
    const float protectedPeak = attackReturn(effect, 1);
    if (open < 0.05f || protectedPeak < 0 || protectedPeak > open * 0.1f) {
        return 2;
    }
    effect.setCurrentProgram(7); // Dense Ensemble
    std::unique_ptr<AudioProcessorEditor> editor(effect.createEditor());
    editor->addToDesktop(0);
    editor->setVisible(true);
    if (argc > 1) {
        FileOutputStream stream { File(argv[1]) };
        stream.setPosition(0);
        stream.truncate();
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.f);
        if (!PNGImageFormat().writeImageToStream(image, stream)) {
            return 3;
        }
    }
    if (!checkDial(effect, *editor)) {
        return 11;
    }
    if (!checkGesture(effect, *editor)) {
        return 4;
    }
    effect.setCurrentProgram(0);
    effect.state.getParameter("depth")->setValueNotifyingHost(0);
    effect.state.getParameter("protect")->setValueNotifyingHost(0);
    effect.state.getParameter("body")->setValueNotifyingHost(1);
    if (!checkVoiceCount(effect, *editor)) {
        return 7;
    }
    return checkFeedbackSwitch() && checkLiveSwitch(effect, 2) && checkLiveSwitch(effect, 7) ? 0 : 8;
}
