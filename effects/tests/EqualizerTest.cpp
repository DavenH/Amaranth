#include "../Processor.h"

using namespace Effects;

static bool checkFlatPreset(Processor& effect) {
    effect.setCurrentProgram(0);
    effect.setRateAndBufferSizeDetails(48000, 128);
    effect.prepareToPlay(48000, 128);
    AudioBuffer<float> audio(2, 1024);
    Random random(55);
    for (int ch : { 0, 1 }) {
        for (int i = 0; i < audio.getNumSamples(); ++i) {
            audio.setSample(ch, i, random.nextFloat() - 0.5f);
        }
    }
    auto input = audio;
    MidiBuffer midi;
    effect.processBlock(audio, midi);
    effect.releaseResources();
    for (int ch : { 0, 1 }) {
        if (!std::equal(input.getReadPointer(ch), input.getReadPointer(ch) + input.getNumSamples(),
                audio.getReadPointer(ch))) {
            return false;
        }
    }
    return true;
}

int main() {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*processor);
    if (!checkFlatPreset(effect)) {
        std::cerr << "Flat EQ changed the signal" << std::endl;
        return 6;
    }
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    editor->setVisible(true);
    // The signed dB labels must clear the clipping edge of the plot.
    const auto margin = editor->createComponentSnapshot({ 18, 44, 38, 174 });
    Rectangle<int> ink;
    for (int y = 0; y < margin.getHeight(); ++y) {
        for (int x = 0; x < margin.getWidth(); ++x) {
            if (margin.getPixelAt(x, y).getRed() > 80) {
                ink = ink.getUnion({ x, y, 1, 1 });
            }
        }
    }
    if (ink.isEmpty() || std::abs(ink.getCentreX() - margin.getWidth() / 2) > 2) {
        std::cerr << "dB ink " << ink.toString() << " in " << margin.getBounds().toString() << std::endl;
        return 5;
    }
    auto value = [&](int i) { return effect.state.getRawParameterValue(effect.controls[i].id)->load(); };
    for (int i = 0; i < 5; ++i) {
        const float hz = value(3 * i);
        const Point<float> start(56 + 568 * std::log10(hz / 20) / 3, 44 + 89 + 6);
        auto* target = editor->getComponentAt(start.roundToInt());
        if (!target || target == editor.get()) {
            return 1;
        }
        const auto from = target->getLocalPoint(editor.get(), start);
        const auto to = from.translated(12, -27);
        auto event = [&](Point<float> p, int mods) {
            return MouseEvent(Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(mods),
                    1, 0, 0, 0, 0, target, target, Time(200), from, Time(100), 1, p != from);
        };
        target->mouseDown(event(from, ModifierKeys::leftButtonModifier));
        target->mouseDrag(event(to, ModifierKeys::leftButtonModifier));
        target->mouseUp(event(to, 0));
        if (std::abs(value(i * 3) - hz * std::pow(1000.f, 12.f / 568)) > 0.51f
                || std::abs(value(i * 3 + 1) - 6) > 0.01f) {
            return 2;
        }
        MouseWheelDetails wheel {};
        wheel.deltaY = 1;
        target->mouseWheelMove(event(to, 0), wheel);
        const float expected = i == 0 || i == 4 ? 0.f : 2.86f;
        if (std::abs(value(i * 3 + 2) - expected) > 0.01f) {
            return 3;
        }
        target->mouseDown(event(to, ModifierKeys::rightButtonModifier));
        if (std::abs(value(i * 3) - hz) > 0.01f || std::abs(value(i * 3 + 1)) > 0.01f) {
            std::cerr << i << " reset " << value(i * 3) << " " << value(i * 3 + 1) << std::endl;
            return 4;
        }
    }
    std::cout << "EQ frequency, gain, Q and reset passed" << std::endl;
}
