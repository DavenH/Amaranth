#include "../Processor.h"

using namespace Effects;

int main() {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*processor);
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    editor->setVisible(true);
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
