#include "../DistortionModel.h"

using namespace Effects;

static AudioBuffer<float> render(Processor& effect, double rate) {
    effect.setRateAndBufferSizeDetails(rate, 511);
    effect.prepareToPlay(rate, 511);
    AudioBuffer<float> audio(2, 16384);
    for (int i = 0; i < audio.getNumSamples(); ++i) {
        const double t = i * MathConstants<double>::twoPi / rate;
        const float sample = 0.18f * std::sin(220 * t) + 0.09f * std::sin(1234 * t) + 0.04f * std::cos(6100 * t);
        audio.setSample(0, i, sample);
        audio.setSample(1, i, sample * 0.5f);
    }
    MidiBuffer midi;
    effect.processBlock(audio, midi);
    effect.releaseResources();
    return audio;
}

static bool checkPrograms(Processor& effect) {
    for (int i = 0; i < effect.getNumPrograms(); ++i) {
        effect.setCurrentProgram(i);
        auto audio = render(effect, 48000);
        const float rms = audio.getRMSLevel(0, 8192, 8192);
        const float peak = audio.getMagnitude(0, 16384);
        std::cout << effect.presetTitle() << "  " << rms << "  " << peak << std::endl;
        if (!(rms > 0.1f && rms < 0.18f && peak < 1 && audio.getRMSLevel(1, 8192, 8192) > 0.01f)) {
            return false;
        }
    }
    effect.setCurrentProgram(2);
    auto after = render(effect, 44100);
    effect.state.getParameter("first")->setValueNotifyingHost(1);
    auto before = render(effect, 44100);
    before.addFrom(0, 0, after, 0, 0, 16384, -1);
    if (before.getRMSLevel(0, 8192, 8192) < 0.003f) {
        return false;
    }
    effect.setCurrentProgram(effect.getNumPrograms() - 1);
    effect.prepareToPlay(44100, 511);
    AudioBuffer<float> impulse(2, 511);
    impulse.clear();
    impulse.setSample(0, 0, 1);
    MidiBuffer midi;
    effect.processBlock(impulse, midi);
    const int latency = effect.getLatencySamples();
    if (impulse.getSample(0, latency) < 0.999f || impulse.getMagnitude(1, 0, 511) != 0) {
        return false;
    }
    impulse.clear();
    impulse.setSample(1, 510, 0.5f);
    effect.processBlock(impulse, midi);
    impulse.clear();
    impulse.setSample(0, 0, 1);
    effect.processBlockBypassed(impulse, midi);
    effect.releaseResources();
    return impulse.getSample(1, latency - 1) == 0.5f && impulse.getSample(0, latency) == 1;
}

static DistortionModel stored(Processor& effect) {
    MemoryBlock block;
    effect.getStateInformation(block);
    auto xml = AudioProcessor::getXmlFromBinary(block.getData(), (int) block.getSize());
    return DistortionModel::load(ValueTree::fromXml(*xml).getChildWithName("Distortion"));
}

static void drag(Component& graph, Point<float> start, Point<float> end, int mods = 0) {
    const auto event = [&](Point<float> p, int flags) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(flags),
                1, 0, 0, 0, 0, &graph, &graph, Time(200), start, Time(100), 1, p != start);
    };
    graph.mouseDown(event(start, mods | ModifierKeys::leftButtonModifier));
    graph.mouseDrag(event(end, mods | ModifierKeys::leftButtonModifier));
    graph.mouseUp(event(end, 0));
}

static bool checkEditor(Processor& effect, Component& editor) {
    effect.setCurrentProgram(0);
    auto* graph = editor.findChildWithID("contours");
    if (!graph || graph->getHeight() != 368 || editor.getComponentAt(148, 270) != graph) {
        return false;
    }
    for (int scale : { 1, 2 }) {
        auto image = graph->createComponentSnapshot({ 120, 213, 16, 16 }, true, (float) scale);
        int pixels = 0;
        for (int x = 0; x < image.getWidth(); ++x) {
            auto pixel = image.getPixelAt(x, 8 * scale);
            pixels += pixel.getRed() > 170 && pixel.getBlue() < 140;
        }
        if (pixels < scale || pixels > 5 * scale) {
            return false;
        }
    }
    drag(*graph, { 128, 227 }, { 164, 192 });
    drag(*graph, { 465, 8 }, { 465, 42 });
    drag(*graph, { 503, 135 }, { 524, 156 });
    drag(*graph, { 524, 156 }, { 524, 136 }, ModifierKeys::altModifier);
    auto edited = stored(effect);
    if (edited.shape[1].x < 0.34f || edited.shape[1].y < 0.46f
            || edited.body.front().y > 0.75f || edited.body[2].sharpness < 0.79f || edited.body[2].y > -0.38f || !effect.presetTitle().endsWith("*")) {
        return false;
    }
    auto click = [&](String name) {
        Button* button = nullptr;
        for (auto* child : editor.getChildren()) {
            if (auto* match = dynamic_cast<Button*>(child->findChildWithID(name))) {
                button = match;
            }
            for (auto* group : child->getChildren()) {
                if (auto* match = dynamic_cast<Button*>(group->findChildWithID(name))) {
                    button = match;
                }
            }
        }
        if (!button || editor.getComponentAt(editor.getLocalPoint(button, button->getLocalBounds().getCentre())) != button) {
            return false;
        }
        button->onClick();
        return true;
    };
    if (!click("compareB") || stored(effect).shape != edited.shape || !click("Next preset")) {
        return false;
    }
    MemoryBlock session;
    effect.getStateInformation(session);
    effect.setCurrentProgram(3);
    effect.setStateInformation(session.getData(), (int) session.getSize());
    return effect.comparing() && effect.getCurrentProgram() == 1
            && click("compareA") && stored(effect).shape == edited.shape
            && stored(effect).body == edited.body && click("Previous preset")
            && effect.getCurrentProgram() == effect.getNumPrograms() - 1;
}

static bool checkImport(Processor& effect, Component& editor) {
    const auto file = File::getCurrentWorkingDirectory().getChildFile("effects/Ping.wav");
    auto& drop = dynamic_cast<FileDragAndDropTarget&>(*editor.findChildWithID("contours"));
    effect.setCurrentProgram(2);
    drop.filesDropped({ file.getFullPathName() }, 0, 0);
    const auto original = render(effect, 48000);
    TemporaryFile temporary(".amfx");
    const auto path = temporary.getFile();
    if (!effect.savePreset(path)) {
        return false;
    }
    effect.setCurrentProgram(0);
    const bool loaded = effect.loadPreset(path);
    const auto model = stored(effect);
    if (!loaded || !model.imported || model.imported->audio.getNumSamples() != 5760) {
        return false;
    }
    auto copy = render(effect, 48000);
    copy.addFrom(0, 0, original, 0, 0, 16384, -1);
    return copy.getMagnitude(0, 0, 16384) < 0.0001f;
}

int main() {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*processor);
    if (!checkPrograms(effect)) {
        return 1;
    }
    std::unique_ptr<AudioProcessorEditor> editor(effect.createEditor());
    editor->setVisible(true);
    if (!checkEditor(effect, *editor)) {
        return 2;
    }
    if (!checkImport(effect, *editor)) {
        return 3;
    }
    std::cout << "Distortion programs, routing, latency, curve editing, A/B and embedded IR passed" << std::endl;
}
