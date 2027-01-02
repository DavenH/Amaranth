#include <UI/Properties/PropertyControls.h>

#include "../Processor.h"

using namespace Effects;

static void set(Processor& effect, const String& id, float value) {
    auto& parameter = *effect.state.getParameter(id);
    parameter.setValueNotifyingHost(parameter.convertTo0to1(value));
}

static AudioBuffer<float> render(Processor& effect, int frames) {
    AudioBuffer<float> audio(2, frames);
    for (int i = 0; i < frames; ++i) {
        audio.setSample(0, i, 1.f);
        audio.setSample(1, i, -0.5f);
    }
    MidiBuffer midi;
    effect.processBlock(audio, midi);
    return audio;
}

static bool balance(Processor& effect) {
    auto flat = render(effect, 19);
    if (flat.getSample(0, 0) != 1 || flat.getSample(1, 18) != -0.5f) {
        return false;
    }
    set(effect, "pan", 100);
    const auto ramp = render(effect, 481);
    for (int i = 0; i < 481; ++i) {
        if (std::abs(ramp.getSample(0, i) - jmax(0.f, 1.f - (i + 1) / 480.f)) > 0.0001f
                || ramp.getSample(1, i) != -0.5f) {
            return false;
        }
    }
    set(effect, "gain", -6);
    set(effect, "pan", -50);
    auto trim = render(effect, 500);
    const float target = Decibels::decibelsToGain(-6.f);
    return std::abs(trim.getSample(0, 499) - target) < 0.00001f
            && std::abs(trim.getSample(1, 499) + 0.25f * target) < 0.00001f;
}

static bool ring(Processor& effect) {
    for (int rate : { 44100, 48000 }) {
        effect.setRateAndBufferSizeDetails(rate, 17);
        effect.prepareToPlay(rate, 17);
        for (float mix : { 0.f, 0.5f, 1.f }) {
            set(effect, "frequency", 1200);
            set(effect, "wet", mix * 100);
            effect.reset();
            const auto result = render(effect, 1025);
            for (int i = 0; i < 1025; ++i) {
                const double gain = 1 - mix + mix * std::sin(MathConstants<double>::twoPi * 1200 * i / rate);
                if (std::abs(result.getSample(0, i) - gain) > 0.00005
                        || std::abs(result.getSample(1, i) + 0.5 * gain) > 0.00005) {
                    return false;
                }
            }
        }
    }
    return true;
}

static bool crush(Processor& effect) {
    for (float mix : { 0.f, 0.5f, 1.f }) {
        for (int period : { 1, 5 }) {
            set(effect, "bits", 3);
            set(effect, "reduction", (float) period);
            set(effect, "wet", mix * 100);
            effect.reset();
            auto input = [](int i) { return (i % 7 - 3) * 0.2f; };
            AudioBuffer<float> audio(2, 64);
            for (int i = 0; i < 64; ++i) {
                audio.setSample(0, i, input(i));
                audio.setSample(1, i, -input(i));
            }
            MidiBuffer midi;
            effect.processBlock(audio, midi);
            for (int i = 0; i < 64; ++i) {
                const float held = std::round(input(i - i % period) * 4) / 4;
                const float expected = input(i) * (1 - mix) + held * mix;
                if (std::abs(audio.getSample(0, i) - expected) > 0.00001f
                        || std::abs(audio.getSample(1, i) + expected) > 0.00001f) {
                    return false;
                }
            }
        }
    }
    return true;
}

static void dragUp(Component& target, Point<float> start) {
    const auto now = Time::getCurrentTime();
    auto event = [&](int offset, int buttons) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), start.translated(0, -offset),
                ModifierKeys(buttons), 1, 0, 0, 0, 0, &target, &target, now, start, now, 1, offset != 0);
    };
    target.mouseDown(event(0, ModifierKeys::leftButtonModifier));
    target.mouseDrag(event(200, ModifierKeys::leftButtonModifier));
    target.mouseUp(event(200, 0));
}

static void capture(Component& editor, const File& folder, const String& name) {
    if (folder.isDirectory()) {
        auto stream = folder.getChildFile(name + ".png").createOutputStream();
        if (!stream) {
            throw std::runtime_error("Could not write editor snapshot");
        }
        stream->setPosition(0);
        stream->truncate();
        PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()), *stream);
    }
}

static bool controls(Processor& effect, const File& folder) {
    std::unique_ptr<AudioProcessorEditor> editor(effect.createEditor());
    editor->addToDesktop(0);
    editor->setVisible(true);
    capture(*editor, folder, effect.getName());
    const auto grab = [&](int i) {
        return Point<int>(18 + (editor->getWidth() - 36) * (2 * i + 1) / (2 * (effect.columns + 1)), editor->getHeight() - 39);
    };
    for (int i = 0; i < effect.columns; ++i) {
        const auto point = grab(i);
        auto* slider = dynamic_cast<Amaranth::Properties::PrecisionSlider*>(editor->getComponentAt(point));
        auto* param = effect.state.getParameter(effect.controls[i].id);
        if (!slider || slider->getSliderStyle() != Slider::RotaryVerticalDrag
                || slider->getName() != effect.controls[i].name || !param->isAutomatable()) {
            return false;
        }
        const float initial = param->getValue();
        if (!slider->keyPressed(KeyPress(KeyPress::rightKey)) || param->getValue() <= initial) {
            return false;
        }
    }
    MemoryBlock state;
    effect.getStateInformation(state);
    for (int i = 0; i < effect.columns; ++i) {
        const auto point = grab(i);
        auto* target = editor->getComponentAt(point);
        dragUp(*target, target->getLocalPoint(editor.get(), point.toFloat()));
        if (effect.state.getParameter(effect.controls[i].id)->getValue() < 0.9999f) {
            return false;
        }
    }
    capture(*editor, folder, effect.getName() + "Max");
    effect.setStateInformation(state.getData(), (int) state.getSize());
    for (auto& control : effect.controls) {
        const float restored = effect.state.getRawParameterValue(control.id)->load();
        if (std::abs(restored - control.initial - control.step) > 0.001f) {
            return false;
        }
    }
    return true;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*plugin);
    effect.setRateAndBufferSizeDetails(48000, 17);
    effect.prepareToPlay(48000, 17);
    if (!controls(effect, argc > 1 ? File(argv[1]) : File())) {
        return 1;
    }
    effect.setCurrentProgram(0);
    effect.reset();
    if (effect.getName() == "Balance") {
        return balance(effect) ? 0 : 2;
    }
    if (effect.getName() == "Ring Modulator") {
        return ring(effect) ? 0 : 3;
    }
    return crush(effect) ? 0 : 4;
}
