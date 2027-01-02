#include <Audio/CycleDsp/LinkedCompressor.h>
#include <UI/CompressorTransfer.h>

#include "../Processor.h"

using namespace Effects;

namespace {

bool checkCurve() {
    CycleDsp::CompressorCurve curve;
    curve.configure(-18, 3, 12);
    if (curve.reduction(-24) != 0 || std::abs(curve.reduction(-18) - 1) > 0.001f
            || std::abs(curve.reduction(-12) - 4) > 0.001f) {
        return false;
    }
    curve.configure(-18, 3, 0);
    if (curve.reduction(-18) != 0 || std::abs(curve.reduction(-15) - 2) > 0.001f) {
        return false;
    }

    for (float ratio : { 1.f, 1.1f, 3.f, 20.f }) {
        for (float threshold : { -60.f, -18.f, -0.1f, 0.f }) {
            for (double x : { 0., 0.25, 0.8, 1. }) {
                for (double y : { 0., 0.1, 0.9, 1. }) {
                    curve.configure(threshold, ratio, 36.f, { { x, y }, 1 });
                    float last = 0;
                    for (int i = -800; i <= 240; ++i) {
                        const float reduction = curve.reduction(i / 10.f);
                        if (!std::isfinite(reduction) || reduction < last - 1.e-4f || reduction > last + 0.1001f
                                || (ratio == 1 && reduction != 0)) {
                            return false;
                        }
                        last = reduction;
                    }
                }
            }
        }
    }
    return true;
}

bool checkDetector() {
    const Amaranth::ControlBend bend({ 0.7, 0.2 }, 0.65);
    const Amaranth::CompressorTransfer plot({ 0, 0, 180, 180 }, -24, 3, 2, 12, bend);
    CycleDsp::LinkedCompressor compressor;
    compressor.prepare(48000, 512);
    compressor.configure(-24, 3, 0.1f, 150, 2, 12, bend);
    for (float input : { -40.f, -24.f, -19.f, -12.f, -6.f, 0.f, 4.f }) {
        compressor.reset();
        std::array<float, 512> left, right;
        left.fill(Decibels::decibelsToGain(input));
        right.fill(-0.4f * left[0]);
        compressor.process(left.data(), right.data(), 512);
        const auto measured = plot.point(input, Decibels::gainToDecibels(left.back()));
        if (std::abs(measured.y - plot.responseAt(input).y) > 0.01f
                || std::abs(right.back() + 0.4f * left.back()) > 1.e-6f) {
            return false;
        }
    }
    // Unity ratio must still feed the detector for the next block.
    std::array<float, 512> mono;
    mono.fill(1.f);
    compressor.reset();
    compressor.configure(-24, 1, 0.1f, 150, 0);
    compressor.process(mono.data(), nullptr, 512);
    if (mono.back() != 1.f) {
        return false;
    }
    mono.fill(0.01f);
    compressor.configure(-24, 4, 0.1f, 150, 0);
    compressor.process(mono.data(), nullptr, 512);
    return mono.front() < 0.005f && mono.back() > mono.front();
}

struct Gestures final : AudioProcessorParameter::Listener {
    void parameterValueChanged(int, float) override { ++updates; }
    void parameterGestureChanged(int, bool start) override {
        if (start) {
            ++starts;
        } else {
            ++ends;
        }
    }
    int starts {}, updates {}, ends {};
};

bool checkBandLayout(AudioProcessorEditor& editor) {
    const String names[] { "Low", "Mid", "High" };
    Array<Colour> accents;
    for (int i = 0; i < 3; ++i) {
        const auto& name = names[i];
        auto* graph = editor.getComponentAt(editor.getWidth() * (2 * i + 1) / 6, 120);
        if (!graph || graph->getComponentID() != name.toLowerCase() + "Transfer") {
            return false;
        }
        const auto band = editor.getLocalArea(graph, graph->getLocalBounds());
        const String controls[] { " threshold", " ratio", " makeup" };
        for (int j = 0; j < 3; ++j) {
            const int x = band.getX() + band.getWidth() * (2 * j + 1) / 6;
            auto* knob = dynamic_cast<Slider*>(editor.getComponentAt(x, band.getBottom() + 50));
            if (!knob || knob->getName() != name + controls[j]
                    || std::abs(knob->getBounds().getCentreX() - x) > 1) {
                return false;
            }
            const auto accent = knob->findColour(Slider::rotarySliderFillColourId);
            accents.addIfNotAlreadyThere(accent);
            if (accents.size() != i + 1 || accents.getLast() != accent) {
                return false;
            }
        }
    }
    const String global[] { "Drive", "Low split", "High split", "Attack", "Release", "Ceiling" };
    const int centres[] { 132, 245, 321, 435, 511, 624 };
    for (int i = 0; i < 6; ++i) {
        auto* knob = dynamic_cast<Slider*>(editor.getComponentAt(centres[i], editor.getHeight() - 40));
        if (!knob || knob->getName() != global[i]) {
            return false;
        }
        const auto accent = knob->findColour(Slider::rotarySliderFillColourId);
        accents.addIfNotAlreadyThere(accent);
        if (accents.size() != 4 || accents.getLast() != accent) {
            return false;
        }
    }
    return true;
}

bool checkEditing(Processor& processor, AudioProcessorEditor& editor, const File& folder) {
    auto value = [&](const String& id) { return processor.state.getRawParameterValue(id)->load(); };
    auto drag = [&](int band, Point<float> start, Point<float> delta, bool wheel = false, bool reset = false) {
        auto* target = editor.getComponentAt((start + Point<float>(18 + band * 220, 44)).roundToInt());
        auto event = [&](Point<float> p, int flags) {
            return MouseEvent(Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(flags), 1, 0, 0, 0, 0,
                    target, target, Time(200), start, Time(100), 1, p != start);
        };
        const int button = reset ? ModifierKeys::rightButtonModifier : ModifierKeys::leftButtonModifier;
        const bool scrollOnly = wheel && delta.isOrigin();
        if (!scrollOnly) {
            target->mouseDown(event(start, button));
            if (!reset) {
                target->mouseDrag(event(start + delta, button));
            }
        }
        if (wheel) {
            MouseWheelDetails details {};
            details.deltaY = 0.6f;
            target->mouseWheelMove(event(start + delta, scrollOnly ? 0 : button), details);
        }
        if (!scrollOnly) {
            target->mouseUp(event(start + delta, 0));
        }
        target->mouseExit(event(start + delta, 0));
    };

    Gestures trace;
    auto* low = processor.state.getParameter("low");
    low->addListener(&trace);
    drag(0, { 138, 60 }, { -50, 0 });
    low->removeListener(&trace);
    auto* slider = dynamic_cast<Slider*>(editor.getComponentAt(52, 275));
    if (trace.starts != 1 || trace.ends != 1 || trace.updates == 0 || value("low") > -33
            || slider == nullptr || std::abs(slider->getValue() - value("low")) > 0.01
            || value("mid") != -18 || value("high") != -18) {
        return false;
    }
    drag(1, { 166, 49 }, { 12, 6 }, true);
    drag(1, { 64, 126 }, { 0, -12 });
    drag(2, { 195, 31 }, { 0, 11 });
    drag(0, { 155, 170 }, { 50, 0 });
    if (value("lowKnee") != 12) {
        return false;
    }
    drag(0, { 88, 105 }, {}, true);
    if (value("midBendX") < 0.68f || value("midBendY") > 0.22f || value("midSharpness") < 0.35f
            || std::abs(value("midGain") - 4) > 0.1f || value("highRatio") < 3.2f
            || std::abs(value("lowKnee") - 19.2f) > 0.01f) {
        return false;
    }

    MemoryBlock state;
    processor.getStateInformation(state);
    if (folder.isDirectory()) {
        const auto image = editor.createComponentSnapshot(editor.getLocalBounds(), true, 2.f);
        auto stream = folder.getChildFile("MaximizerEdited.png").createOutputStream();
        stream->setPosition(0);
        stream->truncate();
        PNGImageFormat().writeImageToStream(image, *stream);
    }
    drag(1, { 166, 37 }, {}, false, true);
    if (std::abs(value("midBendX") - 0.5f) > 0.001f || std::abs(value("midBendY") - 0.5f) > 0.001f) {
        return false;
    }
    processor.setStateInformation(state.getData(), (int) state.getSize());
    if (value("midBendX") <= 0.68f || value("midBendY") >= 0.22f
            || std::abs(value("lowKnee") - 19.2f) > 0.01f) {
        return false;
    }

    // A knob edit must move the knee's hit target as well as its paint.
    slider->setValue(-30, sendNotificationSync);
    drag(0, { 100, 100 }, { 400, 0 });
    if (std::abs(value("low")) > 0.01f) {
        return false;
    }
    drag(0, { 195, 11 }, { -400, 0 });
    return value("low") == -60.f;
}

}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    if (!checkCurve()) {
        std::cerr << "Knee or monotonicity check failed" << std::endl;
        return 1;
    }
    if (!checkDetector()) {
        std::cerr << "Detector and graph differ" << std::endl;
        return 2;
    }
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    editor->setVisible(true);
    if (!checkBandLayout(*editor)) {
        std::cerr << "Band knobs do not align with their transfer curves" << std::endl;
        return 4;
    }
    if (!checkEditing(dynamic_cast<Processor&>(*processor), *editor, argc > 1 ? File(argv[1]) : File())) {
        std::cerr << "Graph edit, gesture or recall failed" << std::endl;
        return 3;
    }
    std::cout << "Maximizer transfer, linked gain, graph edits and recall passed" << std::endl;
}
