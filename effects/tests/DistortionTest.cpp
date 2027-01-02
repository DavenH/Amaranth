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
    const auto expected = render(effect, 44100);
    MemoryBlock state;
    effect.getStateInformation(state);
    auto legacy = AudioProcessor::getXmlFromBinary(state.getData(), (int) state.getSize());
    auto* order = legacy->createNewChildElement("PARAM");
    order->setAttribute("id", "first");
    order->setAttribute("value", 1);
    AudioProcessor::copyXmlToBinary(*legacy, state);
    effect.setCurrentProgram(0);
    effect.setStateInformation(state.getData(), (int) state.getSize());
    auto restored = render(effect, 44100);
    restored.addFrom(0, 0, expected, 0, 0, 16384, -1);
    if (effect.state.getParameter("first") || effect.state.copyState().getChildWithProperty("id", "first").isValid()
            || restored.getMagnitude(0, 0, 16384) > 0.0001f) {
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
    if (start != end) {
        graph.mouseDrag(event(end, mods | ModifierKeys::leftButtonModifier));
    }
    graph.mouseUp(event(end, 0));
}

static bool press(Component& editor, int x, int y, String name) {
    auto* button = dynamic_cast<Button*>(editor.getComponentAt(x, y));
    if (!button || !button->isEnabled() || button->getButtonText() != name) {
        std::cerr << "Missing command " << name << std::endl;
        return false;
    }
    const auto centre = button->getLocalBounds().toFloat().getCentre();
    drag(*button, centre, centre);
    return true;
}

static bool checkEditor(Processor& effect, Component& editor) {
    effect.setCurrentProgram(0);
    auto* graph = editor.findChildWithID("contours");
    if (!graph || graph->getHeight() - stageHeaderHeight != 368 || editor.getComponentAt(148, 270) != graph) {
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
        auto image = graph->createComponentSnapshot({ 135, 213 + stageHeaderHeight, 16, 16 }, true, (float) scale);
        int pixels = 0;
        for (int x = 0; x < image.getWidth(); ++x) {
            auto pixel = image.getPixelAt(x, 8 * scale);
            pixels += pixel.getRed() > 170 && pixel.getBlue() < 140;
        }
        if (pixels < scale || pixels > 5 * scale) {
            return false;
        }
    }
    drag(*graph, { 143, 227 + stageHeaderHeight }, { 179, 192 + stageHeaderHeight });
    drag(*graph, { 524, 8 + stageHeaderHeight }, { 524, 42 + stageHeaderHeight });
    drag(*graph, { 558, 135 + stageHeaderHeight }, { 579, 156 + stageHeaderHeight });
    drag(*graph, { 579, 156 + stageHeaderHeight }, { 579, 136 + stageHeaderHeight }, ModifierKeys::altModifier);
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
    if (!gain || editor.getComponentAt(970, 52 + stageHeaderHeight) != gain) {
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
    if (!stored(effect).direct() || !press(editor, 907, 62, "Fit curve")) {
        return false;
    }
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
    if (!press(editor, 966, 62, "Use file") || !stored(effect).direct()
            || stored(effect).gain.points != fitted.gain.points) {
        return false;
    }
    capture(editor, folder, "Original");
    return press(editor, 966, 62, "Reset IR") && !stored(effect).imported
            && stored(effect).body == DistortionModel().body && stored(effect).gain.unity();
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
    for (int y = 56 + stageHeaderHeight; y < 400 + stageHeaderHeight; ++y) {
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
    if (!press(editor, 636, 62, "Off") || effect.state.getParameter("ir")->getValue() != 0
            || effect.state.getParameter("shape")->getValue() != 1) {
        return false;
    }
    capture(editor, folder, "ShaperOnly");
    auto shaper = render(effect, 48000);
    if (!press(editor, 674, 62, "On") || effect.state.getParameter("ir")->getValue() != 1) {
        return false;
    }
    auto both = render(effect, 48000);
    both.addFrom(0, 0, shaper, 0, 0, both.getNumSamples(), -1);
    if (both.getMagnitude(0, both.getNumSamples()) < 0.01f
            || !press(editor, 487, 22, "Off") || effect.state.getParameter("auto")->getValue() != 0
            || !press(editor, 145, 62, "Off") || effect.state.getParameter("shape")->getValue() != 0
            || !press(editor, 793, 62, "Gain") || editor.getComponentAt(970, 88)->getComponentID() != "irGain"
            || !press(editor, 734, 62, "Waveform") || editor.getComponentAt(970, 88)->getComponentID() != "contours") {
        return false;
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

static bool checkSampleRuler(Processor& effect, Component& editor) {
    effect.setCurrentProgram(0);
    auto* length = effect.state.getParameter("length");
    const auto ruler = [&] {
        return editor.createComponentSnapshot({ 530, 300, 470, 13 });
    };
    const auto shortIR = ruler();
    length->setValueNotifyingHost(1);
    const auto longIR = ruler();
    if (!press(editor, 793, 62, "Gain")) {
        return false;
    }
    const auto gain = ruler();
    // Every major tick after zero should get a new label at 16384 samples.
    for (int i = 1; i <= 8; ++i) {
        const int centre = 12 + roundToInt(428.f * i / 8);
        int changed = 0;
        for (int x = centre - 20; x < centre + 20; ++x) {
            for (int y = 0; y < gain.getHeight(); ++y) {
                const auto pixel = longIR.getPixelAt(x, y);
                if (pixel != gain.getPixelAt(x, y)) {
                    return false;
                }
                changed += std::abs(pixel.getGreen() - shortIR.getPixelAt(x, y).getGreen()) > 20;
            }
        }
        if (changed < 10) {
            return false;
        }
    }
    return press(editor, 734, 62, "Waveform");
}

static bool checkInput(Processor& effect, Component& editor, File folder) {
    effect.setCurrentProgram(2);
    effect.setRateAndBufferSizeDetails(48000, 512);
    effect.prepareToPlay(48000, 512);
    const auto tick = [] {
        Thread::sleep(55);
        Timer::callPendingTimersSynchronously();
    };
    tick();
    const auto before = capture(editor, folder, "Quiet");
    tick();
    AudioBuffer<float> audio(2, 512);
    for (int i = 0; i < 512; ++i) {
        const float wave = 1 - std::cos(i * MathConstants<float>::twoPi / 128);
        audio.setSample(0, i, 0.1f * wave);
        audio.setSample(1, i, -0.075f * wave);
    }
    MidiBuffer midi;
    effect.processBlock(audio, midi);
    tick();
    const auto live = capture(editor, folder, "Drive");
    effect.releaseResources();
    // Tube Preamp drives +0.20 and -0.15 to +0.785 and -0.227 just before lookup.
    for (int x : { 386, 147 }) {
        int changed = 0;
        for (int y = 100; y < 420; ++y) {
            for (int dx = -3; dx <= 3; ++dx) {
                if (std::abs(live.getPixelAt(x + dx, y).getBlue() - before.getPixelAt(x + dx, y).getBlue()) > 32) {
                    ++changed;
                    break;
                }
            }
        }
        if (changed < 100) {
            std::cerr << "Missing shaper input at " << x << std::endl;
            return false;
        }
    }
    auto* meter = editor.findChildWithID("contours")->findChildWithID("shaperInput");
    return !effect.presetTitle().endsWith("*") && meter && meter->isVisible()
            && press(editor, 145, 62, "Off") && !meter->isVisible();
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    auto& effect = dynamic_cast<Processor&>(*processor);
    if (!checkPrograms(effect)) {
        return 1;
    }
    std::unique_ptr<AudioProcessorEditor> editor(effect.createEditor());
    editor->addToDesktop(0);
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
    if (!checkSampleRuler(effect, *editor)) {
        std::cerr << "Impulse sample ruler failed" << std::endl;
        return 7;
    }
    if (!checkInput(effect, *editor, folder)) {
        return 6;
    }
    std::cout << "Distortion programs, routing, latency, curve editing, A/B and embedded IR passed" << std::endl;
}
