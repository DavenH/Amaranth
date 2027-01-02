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

static bool checkTypefaces(Component& editor) {
    const auto styles = Font::findAllTypefaceStyles("Avenir Next");
    if (!styles.contains("Demi Bold") || !styles.contains("Medium")) {
        return true;
    }
    const auto menu = editor.getLookAndFeel().getPopupMenuFont().getTypefacePtr();
    if (menu->getName() != "Avenir Next" || menu->getStyle() != "Medium") {
        return false;
    }
    bool unit = false;
    bool caption = false;
    for (auto* child : editor.getChildren()) {
        if (auto* label = dynamic_cast<Label*>(child)) {
            const auto face = label->getFont().getTypefacePtr();
            if (face->getName() != menu->getName()) {
                return false;
            }
            unit |= label->getText() == "ms" && face->getStyle() == "Medium";
            caption |= label->getText() == "Free time" && face->getStyle() == "Demi Bold";
        }
    }
    return unit && caption;
}

static bool checkEntry(Component& editor, Slider& dial) {
    if (!dial.keyPressed(KeyPress(KeyPress::returnKey))) {
        return false;
    }
    for (auto* child : editor.getChildren()) {
        auto* label = dynamic_cast<Label*>(child);
        if (!label || !label->isBeingEdited()) {
            continue;
        }
        auto* entry = label->getCurrentTextEditor();
        if (!entry || entry->getFont() != label->getFont() || entry->getText() != "250"
                || entry->getHighlightedRegion() != Range<int>(0, 3)) {
            return false;
        }
        entry->setText("127.3");
        label->hideEditor(false);
        if (std::abs(dial.getValue() - 127.3) > 0.001 || !dial.keyPressed(KeyPress(KeyPress::returnKey))) {
            return false;
        }
        entry = label->getCurrentTextEditor();
        if (!entry || entry->getText() != "127.3") {
            return false;
        }
        entry->setText("555");
        label->hideEditor(true);
        return std::abs(dial.getValue() - 127.3) < 0.001
                && dial.getBounds().contains(label->getBounds())
                && editor.getComponentAt(label->getBounds().getCentre()) == &dial;
    }
    return false;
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
    if (!checkTypefaces(*editor)) {
        return 9;
    }
    auto* time = processor->getParameters().getFirst();
    using Amaranth::Properties::PrecisionSlider;
    const Point<int> grab(194, 283);
    auto* slider = dynamic_cast<PrecisionSlider*>(editor->getComponentAt(grab));
    if (slider == nullptr || slider->getName() != "Free time") {
        return 1;
    }
    if (slider->getSliderStyle() != Slider::RotaryVerticalDrag
            || slider->getBounds().getCentreY() != grab.y) {
        return 5;
    }
    const auto start = slider->getLocalPoint(editor.get(), grab.toFloat());
    auto event = [&](int y, int mods) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), start.translated(0, -y),
                ModifierKeys(mods), 1, 0, 0, 0, 0, slider, slider, Time(100), start, Time(0), 1, y != 0);
    };
    constexpr int down = ModifierKeys::leftButtonModifier;
    constexpr int fine = down | ModifierKeys::shiftModifier;
    const float initial = time->getValue();
    slider->mouseDown(event(0, down));
    slider->mouseDrag(event(48, down));
    const float ordinary = time->getValue();
    slider->mouseDrag(event(48, fine));
    if (std::abs(ordinary - initial - 0.4f) > 0.001f || time->getValue() != ordinary) {
        return 2;
    }
    slider->mouseDrag(event(96, fine));
    slider->mouseDrag(event(96, down));
    if (std::abs(time->getValue() - ordinary - 0.04f) > 0.001f) {
        return 2;
    }
    slider->mouseDrag(event(-400, down));
    if (time->getValue() != 0) {
        return 3;
    }
    slider->mouseDrag(event(400, down));
    slider->mouseUp(event(400, 0));
    if (time->getValue() != 1) {
        return 3;
    }
    if (!slider->keyPressed(KeyPress(KeyPress::leftKey)) || time->getValue() >= 1) {
        return 4;
    }
    slider->mouseDoubleClick(event(0, down));
    if (std::abs(time->getValue() - initial) > 0.001f || !checkEntry(*editor, *slider)) {
        return 8;
    }
    return checkTaps(*processor, *editor) ? 0 : 6;
}
