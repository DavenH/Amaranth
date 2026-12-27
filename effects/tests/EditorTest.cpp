#include <JuceHeader.h>
#include <UI/Properties/PropertyControls.h>

using namespace juce;

int main() {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    editor->addToDesktop(0);
    editor->setVisible(true);
    auto* time = processor->getParameters().getFirst();
    using Amaranth::Properties::PrecisionSlider;
    const Point<int> grab(150, 269);
    auto* slider = dynamic_cast<PrecisionSlider*>(editor->getComponentAt(grab));
    if (slider == nullptr || slider->getName() != "Time") {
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
    if (std::abs(ordinary - initial - 0.2f) > 0.001f || std::abs(fine - ordinary - 0.02f) > 0.001f) {
        return 2;
    }
    if (drag(-400, 0) != 0 || drag(400, 0) != 1) {
        return 3;
    }
    if (!slider->keyPressed(KeyPress(KeyPress::leftKey)) || time->getValue() >= 1) {
        return 4;
    }
    return 0;
}
