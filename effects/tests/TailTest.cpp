#include "../TailEditor.h"

using namespace Effects;

static bool checkMesh() {
    constexpr int frames = 48000;
    AudioBuffer<float> audio(2, frames);
    for (int i = 0; i < frames; ++i) {
        audio.setSample(0, i, std::sin(MathConstants<double>::twoPi * 125 * i / frames));
        audio.setSample(1, i, std::sin(MathConstants<double>::twoPi * 8000 * i / frames));
    }
    TailMesh mesh;
    const auto input = audio;
    mesh.apply(audio, frames);
    for (int ch = 0; ch < 2; ++ch) {
        if (!std::equal(audio.getReadPointer(ch), audio.getReadPointer(ch) + frames, input.getReadPointer(ch))) {
            return false;
        }
    }
    for (int i = 5; i <= TailMesh::octaves; ++i) {
        mesh.slices.back().points[i].db = -12;
    }
    mesh.apply(audio, frames);
    auto ratio = [&](int ch, int start) {
        return audio.getRMSLevel(ch, start, 2400) / input.getRMSLevel(ch, start, 2400);
    };
    return std::abs(ratio(0, 0) - 1) < 0.001f && std::abs(ratio(0, 45600) - 1) < 0.001f
            && std::abs(ratio(1, 0) - 1) < 0.001f && std::abs(ratio(1, 45600) - 0.27f) < 0.015f
            && std::abs(ratio(1, 34800) - 0.5f) < 0.015f;
}

static bool checkBetweenHops() {
    // Centre an 8 ms dip halfway between the former 512-sample hops.
    constexpr int frames = 49152;
    constexpr int centre = frames / 2 + 256;
    TailMesh mesh;
    const auto flat = mesh.slices.front().points;
    mesh.slices.clear();
    for (int sample : { 0, centre - 192, centre, centre + 192, frames }) {
        auto points = flat;
        if (sample == centre) {
            for (auto& p : points) {
                p.db = -18;
            }
        }
        mesh.slices.push_back({ (float) sample / frames, points });
    }
    AudioBuffer<float> signal(1, frames);
    FloatVectorOperations::fill(signal.getWritePointer(0), 1.f, frames);
    mesh.apply(signal, 48000);
    const auto* data = signal.getReadPointer(0);
    return data[centre] < 0.8f && data[centre] > 0.6f
            && std::abs(data[0] - 1) < 1.e-5f && std::abs(data[frames - 1] - 1) < 1.e-5f;
}

static bool checkMovingPeak() {
    TailMesh mesh;
    auto& pole = mesh.slices[1].points[4];
    pole.db = 15;
    pole.phase = 0.5f;
    pole.sharpness = 1;
    float db[901];
    std::vector<float> scales;
    mesh.response(0.5f, db, 901, scales);
    const float peak = db[450];
    if (peak < 13 || db[400] > peak - 3) {
        return false;
    }
    pole.sharpness = 0;
    mesh.response(0.5f, db, 901, scales);
    if (db[450] >= peak - 1) {
        return false;
    }
    const int added = mesh.selectOrInsert(0.25f, 0.01f, true);
    const auto& halfway = mesh.slices[added].points[4];
    if (std::abs(halfway.phase - 425.f / 900) > 0.001f || halfway.db != 7.5f) {
        return false;
    }
    while (mesh.removePoint(1)) {}
    mesh.slices[1].points.front().db = 12;
    mesh.response(0.25f, db, 901, scales);
    return scales.size() == 2 && db[50] > 9 && db[850] < 3;
}

static bool checkScale(TailEnvelope::Mode mode, float midpoint) {
    TailEnvelope curve;
    curve.mode = mode;
    curve.points = { { 0, 0 }, { 1, -40 } };
    AudioBuffer<float> audio(2, 1024);
    for (int channel = 0; channel < 2; ++channel) {
        FloatVectorOperations::fill(audio.getWritePointer(channel), 1.f, 1024);
    }
    curve.apply(audio);
    return std::abs(audio.getSample(0, 512) - midpoint) < 0.00001f
            && audio.getSample(1, 512) == audio.getSample(0, 512);
}

static void drag(Component& target, Point<float> from, Point<float> to, int mods = ModifierKeys::leftButtonModifier) {
    const auto event = [&](Point<float> p, int flags) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(flags),
                1, 0, 0, 0, 0, &target, &target, Time(200), from, Time(100), 1, p != from);
    };
    target.mouseDown(event(from, mods));
    if (from != to) {
        target.mouseDrag(event(to, mods));
    }
    target.mouseUp(event(to, 0));
}

static ValueTree savedTree(AudioProcessor& processor) {
    MemoryBlock state;
    processor.getStateInformation(state);
    auto xml = AudioProcessor::getXmlFromBinary(state.getData(), (int) state.getSize());
    return ValueTree::fromXml(*xml);
}

static TailEnvelope stored(AudioProcessor& processor) {
    return TailEnvelope::load(savedTree(processor).getChildWithName("Tail"));
}

static bool choose(Component& parent, const String& id) {
    for (auto* child : parent.getChildren()) {
        if (auto* button = dynamic_cast<Button*>(child->findChildWithID(id))) {
            const auto centre = parent.getLocalPoint(button, button->getLocalBounds().getCentre());
            if (parent.getComponentAt(centre) != button) {
                return false;
            }
            button->onClick();
            return true;
        }
    }
    return false;
}

static bool compactIntercept(Component& graph, Point<int> centre) {
    const Rectangle<int> patch = Rectangle<int>(16, 16).withCentre(centre);
    for (int scale : { 1, 2 }) {
        const auto image = graph.createComponentSnapshot(patch, true, (float) scale);
        int width = 0;
        for (int x = 0; x < image.getWidth(); ++x) {
            const auto pixel = image.getPixelAt(x, image.getHeight() / 2);
            if (pixel.getRed() > 145 && pixel.getBlue() < 130) {
                ++width;
            }
        }
        if (width < 2 * scale || width > 4 * scale) {
            return false;
        }
    }
    return true;
}

static bool compactTimeTicks(Component& graph, int baseline) {
    // Measure the visible middle time label below the last grid line.
    const Rectangle<int> strip(graph.getWidth() / 2 - 24, baseline, 48, 16);
    const auto image = graph.createComponentSnapshot(strip, true, 2.f);
    int first = image.getHeight();
    int last = -1;
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            const auto colour = image.getPixelAt(x, y);
            if (colour.getAlpha() > 128 && colour.getGreen() > 90) {
                first = jmin(first, y);
                last = y;
                break;
            }
        }
    }
    return first >= 4 && last < image.getHeight() - 2 && last - first >= 10;
}

static bool checkImages(AudioProcessorEditor& editor, Component& plot, const File& folder) {
    auto capture = [&](String name) {
        const auto image = editor.createComponentSnapshot(editor.getLocalBounds(), true, 2.f);
        if (folder.isDirectory()) {
            auto stream = folder.getChildFile(name + ".png").createOutputStream();
            stream->setPosition(0);
            stream->truncate();
            PNGImageFormat().writeImageToStream(image, *stream);
        }
        return image;
    };
    const auto density = capture("Density");
    if (!compactIntercept(plot, { 267, 83 }) || !compactTimeTicks(plot, 366)
            || !choose(editor, "spectrum")) {
        return false;
    }
    const auto spectrum = capture("Spectrogram");
    int brightDensity = 0;
    int brightSpectrum = 0;
    int changed = 0;
    for (int x = 180; x < 1200; x += 10) {
        for (int y = 220; y < 510; y += 10) {
            brightDensity += density.getPixelAt(x, y).getRed() > 110;
            brightSpectrum += spectrum.getPixelAt(x, y).getRed() > 80;
            changed += density.getPixelAt(x, y) != spectrum.getPixelAt(x, y);
        }
    }
    if (brightDensity < 100 || brightSpectrum < 100 || changed <= 200 || !choose(editor, "mesh")) {
        return false;
    }
    auto* mesh = plot.findChildWithID("tailMesh");
    if (mesh == nullptr || !mesh->isVisible() || !compactIntercept(*mesh, { 42, 261 })
            || !compactTimeTicks(*mesh, 134)) {
        return false;
    }
    auto& processor = dynamic_cast<Processor&>(*editor.getAudioProcessor());
    auto savedMesh = [&] { return TailMesh::load(savedTree(processor).getChildWithName("TailMesh")); };
    drag(*mesh, { 267, 42 }, { 312, 42 });
    // Grab six pixels below the point, moving it in both dimensions.
    drag(*mesh, { 442, 267 }, { 482, 219 });
    drag(*mesh, { 742, 261 }, { 729, 322 });
    drag(*mesh, { 842, 261 }, { 842, 347 });
    drag(*mesh, { 942, 261 }, { 942, 356 });
    // Drag the line outside the hit target to reshape a vertex without moving it.
    drag(*mesh, { 262, 261 }, { 262, 231 });
    if (savedMesh().slices[1].points[2].sharpness == TailMesh::defaultSharpness) {
        return false;
    }
    drag(*mesh, { 192, 215 }, { 192, 215 });
    if (savedMesh().slices.back().points.size() != 11) {
        return false;
    }
    drag(*mesh, { 192, 215 }, { 192, 215 }, ModifierKeys::rightButtonModifier);
    const Point<float> point(482, 213);
    MouseEvent wheelEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys(),
            1, 0, 0, 0, 0, mesh, mesh, Time(200), point, Time(100), 0, false);
    MouseWheelDetails wheel {};
    wheel.deltaY = -0.7f;
    const int previous = processor.revision();
    mesh->mouseWheelMove(wheelEvent, wheel);
    const auto edited = savedMesh();
    if (edited.slices.size() != 4 || std::abs(edited.slices[1].time - 0.3f) > 0.001f
            || edited.slices[1].points[4].sharpness >= 0.2f || edited.slices[1].points[4].db < 7
            || std::abs(edited.slices[1].points[4].phase - 440.f / 900) > 0.001f
            || edited.slices[1].points[8].db > -14) {
        return false;
    }
    MemoryBlock state;
    processor.getStateInformation(state);
    mesh->mouseExit(wheelEvent);
    if (folder.isDirectory()) {
        folder.getChildFile("Mesh.bin").replaceWithData(state.getData(), state.getSize());
    }
    // The edit invalidates the curve immediately. Wait for the worker's image too.
    for (int i = 0; i < 500 && processor.revision() < previous + 2; ++i) {
        Thread::sleep(10);
    }
    if (processor.revision() < previous + 2) {
        return false;
    }
    capture("Mesh");
    drag(*mesh, { 312, 42 }, { 312, 42 }, ModifierKeys::rightButtonModifier);
    if (savedMesh().slices.size() != 3) {
        return false;
    }
    processor.setStateInformation(state.getData(), (int) state.getSize());
    return savedMesh().slices == edited.slices && choose(editor, "gain")
            && choose(editor, "natural") && stored(processor).mode == TailEnvelope::Mode::Natural
            && choose(editor, "log");
}

static bool checkTailRestart(AudioProcessor& processor) {
    // A single nonzero sample after the tail drains must wake both the
    // early response and the long partitions, even off a block boundary.
    constexpr int frames = 127;
    const int blocks = (int) std::ceil(processor.getTailLengthSeconds() * 48000 / frames) + 3;
    AudioBuffer<float> reference(2, frames * blocks);
    AudioBuffer<float> audio(2, frames);
    MidiBuffer midi;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < blocks; ++i) {
            audio.clear();
            if (i == 0) {
                audio.setSample(0, 79, 1.f);
                audio.setSample(1, 79, -0.5f);
            }
            processor.processBlock(audio, midi);
            for (int c = 0; c < 2; ++c) {
                if (pass == 0) {
                    reference.copyFrom(c, i * frames, audio, c, 0, frames);
                } else {
                    audio.addFrom(c, 0, reference, c, i * frames, frames, -1.f);
                }
            }
            if (pass == 1 && audio.getMagnitude(0, frames) > 1.e-6f) {
                return false;
            }
        }
    }
    return reference.getMagnitude(48000, 24000) > 1.e-6f
            && reference.getMagnitude((blocks - 1) * frames, frames) == 0.f;
}

static bool checkPing(AudioProcessorEditor& editor, AudioProcessor& processor) {
    auto* button = dynamic_cast<Button*>(editor.findChildWithID("ping"));
    if (!button || editor.getComponentAt(button->getBounds().getCentre()) != button) {
        return false;
    }
    MidiBuffer midi;
    AudioBuffer<float> audio(2, 512);
    audio.clear();
    processor.processBlock(audio, midi);
    if (audio.getMagnitude(0, 512) > 1.e-7f) {
        return false;
    }
    button->onClick();
    for (int i = 0; i < 500 && audio.getMagnitude(0, 512) < 0.01f; ++i) {
        Thread::sleep(5);
        audio.clear();
        processor.processBlock(audio, midi);
    }
    float peak = audio.getMagnitude(0, 512);
    float late = 0;
    for (int i = 0; i < 250; ++i) {
        audio.clear();
        processor.processBlock(audio, midi);
        const float level = audio.getMagnitude(0, 512);
        peak = jmax(peak, level);
        if (i > 30) {
            late = jmax(late, level);
        }
    }
    std::cout << "Ping peak " << peak << ", wet tail " << late << std::endl;
    return peak > 0.05f && peak < 1 && late > 1.e-5f && audio.getMagnitude(0, 512) < 1.e-7f;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    if (!checkMesh() || !checkBetweenHops() || !checkMovingPeak()) {
        std::cerr << "Mesh filtering failed" << std::endl;
        return 7;
    }
    if (!checkScale(TailEnvelope::Mode::Log, 0.1f) || !checkScale(TailEnvelope::Mode::Linear, 0.505f)) {
        return 1;
    }
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    processor->setRateAndBufferSizeDetails(48000, 512);
    processor->prepareToPlay(48000, 512);
    if (!checkTailRestart(*processor)) {
        std::cerr << "Tail restart failed" << std::endl;
        return 9;
    }
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    editor->setVisible(true);
    auto* plot = editor->findChildWithID("tail");
    auto& reverb = dynamic_cast<Processor&>(*processor);
    for (int i = 0; i < 500 && reverb.revision() == 0; ++i) {
        Thread::sleep(10);
    }
    if (!checkPing(*editor, *processor)) {
        return 8;
    }
    if (!plot || !checkImages(*editor, *plot, argc > 1 ? File(argv[1]) : File())) {
        return 2;
    }
    // The default ramp runs from 0 to -40 dB on a 48 dB axis.
    drag(*plot, { 155, 45 }, { 137, 71 });
    if (stored(*processor).points.front().bend.straight()) {
        return 3;
    }
    constexpr float pixelsPerDb = 358.f / 48;
    drag(*plot, { 600, 126 }, { 630, 8 + 12.5f * pixelsPerDb });
    drag(*plot, { 267, 89 }, { 250, 89 + 5 * pixelsPerDb });
    auto* body = dynamic_cast<Slider*>(editor->getComponentAt(723, editor->getHeight() - 39));
    if (!body || body->getName() != "Body" || std::abs(body->getValue() + 15.0) > 0.1
            || std::abs(reverb.state.getRawParameterValue("body")->load() + 15.f) > 0.1f) {
        return 4;
    }
    MemoryBlock state;
    processor->getStateInformation(state);
    drag(*plot, { 630, 101 }, { 630, 101 }, ModifierKeys::rightButtonModifier);
    if (stored(*processor).points.size() != 3 || !choose(*editor, "linear")
            || stored(*processor).mode != TailEnvelope::Mode::Linear) {
        return 5;
    }
    processor->setStateInformation(state.getData(), (int) state.getSize());
    const auto restored = stored(*processor);
    if (restored.points.size() != 4 || restored.points.front().bend.straight()
            || restored.mode != TailEnvelope::Mode::Log || std::abs(restored.points[2].db + 12.5f) > 0.01f) {
        return 6;
    }
    processor->releaseResources();
    std::cout << "Mesh filtering, views, scale, drag, bend, insertion, deletion and recall passed" << std::endl;
}
