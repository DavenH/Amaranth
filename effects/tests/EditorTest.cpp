#include <JuceHeader.h>
#include <UI/Properties/PropertyControls.h>

using namespace juce;

struct Clock final : AudioPlayHead {
    double bpm = 120;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setBpm(bpm);
        return info;
    }
};

static bool checkTaps(AudioProcessor& processor, Component& editor) {
    Clock clock;
    processor.setPlayHead(&clock);
    processor.setRateAndBufferSizeDetails(48000, 512);
    processor.prepareToPlay(48000, 512);
    auto* time = processor.getParameters().getFirst();
    time->setValueNotifyingHost(time->getDefaultValue());
    auto tap = [&](double tempo, int offset) {
        processor.reset();
        clock.bpm = tempo;
        AudioBuffer<float> audio(2, offset + 1);
        audio.clear();
        audio.setSample(0, 0, 1);
        MidiBuffer midi;
        processor.processBlock(audio, midi);
        return audio.getMagnitude(1, offset - 1) < 1.e-6f
                && std::abs(audio.getSample(0, offset) - 0.4f) < 1.e-5f;
    };
    auto select = [&](String id) {
        for (auto* child : editor.getChildren()) {
            if (auto* button = dynamic_cast<Button*>(child->findChildWithID(id))) {
                button->onClick();
                return true;
            }
        }
        return false;
    };
    const bool passed = tap(90, 12000) && select("1/4") && tap(120, 24000) && tap(90, 32000)
            && select("1/8.") && tap(120, 18000) && select("1/8T") && tap(120, 8000)
            && select("1/2") && tap(30, 192000) && select("Free") && tap(60, 12000);
    processor.setPlayHead(nullptr);
    return passed;
}

int main() {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    MemoryBlock state;
    processor->getStateInformation(state);
    const auto xml = AudioProcessor::getXmlFromBinary(state.getData(), (int) state.getSize());
    if (processor->getName() != "Delay" || !xml || !xml->hasTagName("AmaranthDelay")) {
        return 7;
    }
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    editor->addToDesktop(0);
    editor->setVisible(true);
    auto* time = processor->getParameters().getFirst();
    using Amaranth::Properties::PrecisionSlider;
    const Point<int> grab(150, 269);
    auto* slider = dynamic_cast<PrecisionSlider*>(editor->getComponentAt(grab));
    if (slider == nullptr || slider->getName() != "Free time") {
        return 1;
    }
    if (slider->getIndicatorHeight() != 12.f || slider->getHeight() != 30
            || slider->getBounds().getCentreY() != grab.y) {
        return 5;
    }
    auto now = Time::currentTimeMillis();
    auto drag = [&](int delta, int modifiers) {
        auto* target = editor->getComponentAt(grab);
        const auto start = target->getLocalPoint(editor.get(), grab.toFloat());
        auto event = [&](int offset, int buttons) {
            return MouseEvent(Desktop::getInstance().getMainMouseSource(), start.translated(offset, 0),
                    ModifierKeys(modifiers | buttons), 1, 0, 0, 0, 0, target, target,
                    Time(now + 100), start, Time(now), 1, offset != 0);
        };
        now += 600;
        target->mouseDown(event(0, ModifierKeys::leftButtonModifier));
        target->mouseDrag(event(delta, ModifierKeys::leftButtonModifier));
        target->mouseUp(event(delta, 0));
        return time->getValue();
    };
    const float initial = time->getValue();
    const float ordinary = drag(60, 0);
    const float fine = drag(60, ModifierKeys::shiftModifier);
    std::cout << initial << " -> " << ordinary << " -> " << fine << std::endl;
    if (std::abs(ordinary - initial - 0.4f) > 0.001f || std::abs(fine - ordinary - 0.04f) > 0.001f) {
        return 2;
    }
    if (drag(-400, 0) != 0 || drag(400, 0) != 1) {
        return 3;
    }
    if (!slider->keyPressed(KeyPress(KeyPress::leftKey)) || time->getValue() >= 1) {
        return 4;
    }
    return checkTaps(*processor, *editor) ? 0 : 6;
}
