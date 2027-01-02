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
    // Each stage's knobs stay on its side of the split between the two plots.
    const int y = editor.getHeight() - 39;
    auto* symmetry = dynamic_cast<Slider*>(editor.getComponentAt(394, y));
    auto* length = dynamic_cast<Slider*>(editor.getComponentAt(566, y));
    const auto accent = Slider::rotarySliderFillColourId;
    if (!symmetry || symmetry->getName() != "Half-cycle balance" || symmetry->getRight() > graph->getBounds().getCentreX()
            || !length || length->getName() != "Impulse length" || length->getX() < graph->getBounds().getCentreX()
            || symmetry->findColour(accent) == length->findColour(accent)) {
        return false;
    }
    for (int scale : { 1, 2 }) {
        auto image = graph->createComponentSnapshot({ 135, 213, 16, 16 }, true, (float) scale);
        int pixels = 0;
        for (int x = 0; x < image.getWidth(); ++x) {
            auto pixel = image.getPixelAt(x, 8 * scale);
            pixels += pixel.getRed() > 170 && pixel.getBlue() < 140;
        }
        if (pixels < scale || pixels > 5 * scale) {
            return false;
        }
    }
    drag(*graph, { 143, 227 }, { 179, 192 });
    drag(*graph, { 524, 8 }, { 524, 42 });
    drag(*graph, { 558, 135 }, { 579, 156 });
    drag(*graph, { 579, 156 }, { 579, 136 }, ModifierKeys::altModifier);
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

static Image capture(Component& editor, File folder, String name, float scale = 1.f) {
    auto image = editor.createComponentSnapshot(editor.getLocalBounds(), true, scale);
    if (folder.isDirectory()) {
        const auto path = folder.getChildFile(name + ".png");
        auto stream = path.createOutputStream();
        stream->setPosition(0);
        stream->truncate();
        PNGImageFormat().writeImageToStream(image, *stream);
    }
    return image;
}

static bool checkImport(Processor& effect, Component& editor, File folder) {
    const auto file = File::getCurrentWorkingDirectory().getChildFile("effects/Ping.wav");
    auto& drop = dynamic_cast<FileDragAndDropTarget&>(*editor.findChildWithID("contours"));
    effect.setCurrentProgram(2);
    drop.filesDropped({ file.getFullPathName() }, 0, 0);
    auto* length = effect.state.getParameter("length");
    length->setValueNotifyingHost(2.f / 7);
    capture(editor, folder, "Sample");
    auto* gain = editor.findChildWithID("contours")->findChildWithID("irGain");
    if (!gain || editor.getComponentAt(970, 52) != gain) {
        return false;
    }
    drag(*gain, { 460, 8 }, { 460, 216 });
    capture(editor, folder, "Decay");
    const auto decayed = stored(effect);
    if (decayed.gain.points.size() != 2 || decayed.gain.points.back().db != -48) {
        return false;
    }
    drag(*gain, { 246, 112 }, { 270, 75 });
    if (stored(effect).gain.points.front().bend.straight()) {
        return false;
    }
    drag(*gain, { 158, 177 }, { 172, 180 });
    if (stored(effect).gain.points.size() != 3) {
        return false;
    }
    auto* fit = dynamic_cast<Button*>(editor.findChildWithID("fitIR"));
    if (!fit || !fit->isEnabled() || !stored(effect).direct()) {
        return false;
    }
    fit->onClick();
    const auto fitted = stored(effect);
    if (!fitted.modelled || fitted.body.size() < 3 || fitted.body.size() > 64) {
        return false;
    }
    capture(editor, folder, "Modelled");
    const auto original = render(effect, 48000);
    TemporaryFile temporary(".amfx");
    const auto path = temporary.getFile();
    if (!effect.savePreset(path)) {
        return false;
    }
    effect.setCurrentProgram(0);
    const bool loaded = effect.loadPreset(path);
    const auto model = stored(effect);
    if (!loaded || !model.modelled || model.body != fitted.body || model.gain.points != fitted.gain.points
            || length->getValue() != 2.f / 7
            || !model.imported || model.imported->audio.getNumSamples() != 5760) {
        return false;
    }
    auto copy = render(effect, 48000);
    copy.addFrom(0, 0, original, 0, 0, 16384, -1);
    if (copy.getMagnitude(0, 0, 16384) >= 0.0001f) {
        return false;
    }
    auto* reset = dynamic_cast<Button*>(editor.findChildWithID("resetIR"));
    reset->onClick();
    return stored(effect).direct() && stored(effect).gain.points == fitted.gain.points;
}

static bool checkWindow() {
    DistortionModel model;
    auto source = std::make_shared<Impulse>();
    source->rate = 48000;
    source->audio.setSize(1, 1024);
    source->audio.clear();
    source->audio.setSample(0, 256, 1);
    model.imported = source;
    Impulse kernel;
    model.impulse(kernel, 128, 0);
    if (kernel.audio.getMagnitude(0, 128) != 0 || model.fit(128) || !model.fit(512)) {
        return false;
    }
    model.modelled = false;
    FloatVectorOperations::fill(source->audio.getWritePointer(0), 1.f, 1024);
    model.gain.points.back().db = -48;
    model.impulse(kernel, 512, 0);
    const auto* data = kernel.audio.getReadPointer(0);
    if (data[0] <= 0 || std::abs(data[256] / data[0] - Decibels::decibelsToGain(-24.f)) > 0.0001f) {
        return false;
    }
    model.imported.reset();
    for (int i = 0; i <= 7; ++i) {
        model.impulse(kernel, DistortionModel::samples(i), 320);
        const int n = 128 << i;
        if (kernel.audio.getNumSamples() != n || !(kernel.audio.getMagnitude(0, n) > 1.e-6f)) {
            return false;
        }
    }
    return true;
}

static bool checkToolbar(Processor& effect, Component& editor, File folder) {
    effect.setCurrentProgram(5);
    const auto initial = capture(editor, folder, "Cabinet");
    const auto cached = capture(editor, folder, "Cached");
    auto* highPass = effect.state.getParameter("cut");
    highPass->setValueNotifyingHost(0.f);
    const auto dry = editor.createComponentSnapshot(editor.getLocalBounds());
    int changed = 0;
    for (int y = 56; y < 400; ++y) {
        for (int x = 50; x < 970; ++x) {
            const int a = initial.getPixelAt(x, y).getGreen();
            const int b = cached.getPixelAt(x, y).getGreen();
            const int c = dry.getPixelAt(x, y).getGreen();
            if (std::abs(a - b) > 6 || (x < 490 && b != c)) {
                std::cerr << "Cached plot changed at " << x << ", " << y << "  " << a << " " << b << " " << c << std::endl;
                return false;
            }
            changed += x > 540 && std::abs(c - b) > 32;
        }
    }
    if (changed < 500) {
        return false;
    }
    capture(editor, folder, "Actions", 2.f);
    for (auto id : { "editGain", "shape", "first", "ir", "auto", "loadIR", "fitIR", "resetIR" }) {
        const auto* action = editor.findChildWithID(id);
        if (!action || action->getWidth() != 30 || action->getHeight() != 28
                || editor.getComponentAt(action->getBounds().getCentre()) != action) {
            return false;
        }
        int lit = 0;
        for (int x = action->getX(); x < action->getRight(); ++x) {
            for (int y = 11; y < 33; ++y) {
                lit += initial.getPixelAt(x, y).getBlue() > 70;
            }
        }
        if (lit < 8) {
            std::cerr << id << " missing artwork" << std::endl;
            return false;
        }
    }
    for (int scale : { 1, 2 }) {
        auto pair = editor.createComponentSnapshot({ 609, 10, 52, 24 }, true, (float) scale);
        for (int half : { 0, 1 }) {
            Rectangle<int> ink;
            for (int x = 0; x < 26 * scale; ++x) {
                for (int y = 0; y < 24 * scale; ++y) {
                    if (pair.getPixelAt(x + 26 * scale * half, y).getGreen() > 116) {
                        ink = ink.getUnion({ x, y, 1, 1 });
                    }
                }
            }
            if (ink.isEmpty() || ink.toFloat().getCentre() != Point<float>(13 * scale, 12 * scale)) {
                std::cerr << "Preset arrow bounds " << ink.toString() << std::endl;
                return false;
            }
        }
    }
    return true;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*processor);
    if (!checkPrograms(effect)) {
        return 1;
    }
    std::unique_ptr<AudioProcessorEditor> editor(effect.createEditor());
    editor->setVisible(true);
    const auto folder = argc > 1 ? File(argv[1]) : File();
    if (!checkWindow()) {
        return 5;
    }
    if (!checkToolbar(effect, *editor, folder)) {
        return 4;
    }
    if (!checkEditor(effect, *editor)) {
        return 2;
    }
    if (!checkImport(effect, *editor, folder)) {
        return 3;
    }
    std::cout << "Distortion programs, routing, latency, curve editing, A/B and embedded IR passed" << std::endl;
}
