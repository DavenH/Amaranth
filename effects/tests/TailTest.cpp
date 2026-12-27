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
    for (int i = 5; i < TailMesh::bands; ++i) {
        mesh.slices.back().db[i] = -12;
    }
    mesh.apply(audio, frames);
    auto ratio = [&](int ch, int start) {
        return audio.getRMSLevel(ch, start, 2400) / input.getRMSLevel(ch, start, 2400);
    };
    return std::abs(ratio(0, 0) - 1) < 0.001f && std::abs(ratio(0, 45600) - 1) < 0.001f
            && std::abs(ratio(1, 0) - 1) < 0.001f && std::abs(ratio(1, 45600) - 0.27f) < 0.015f
            && std::abs(ratio(1, 34800) - 0.5f) < 0.015f;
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
            button->onClick();
            return true;
        }
    }
    return false;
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
    if (!choose(plot, "spectrum")) {
        return false;
    }
    const auto spectrum = capture("Spectrogram");
    int changed = 0;
    for (int x = 180; x < 1200; x += 10) {
        for (int y = 220; y < 510; y += 10) {
            changed += density.getPixelAt(x, y) != spectrum.getPixelAt(x, y);
        }
    }
    if (changed <= 200 || !choose(plot, "mesh")) {
        return false;
    }
    auto* mesh = plot.findChildWithID("tailMesh");
    if (mesh == nullptr || !mesh->isVisible()) {
        return false;
    }
    auto& processor = dynamic_cast<Processor&>(*editor.getAudioProcessor());
    auto savedMesh = [&] { return TailMesh::load(savedTree(processor).getChildWithName("TailMesh")); };
    drag(*mesh, { 182, 42 }, { 210, 42 });
    drag(*mesh, { 291, 161 }, { 291, 143 });
    drag(*mesh, { 478, 161 }, { 478, 185 });
    drag(*mesh, { 540, 161 }, { 540, 194 });
    drag(*mesh, { 602, 161 }, { 602, 198 });
    const Point<float> point(291, 143);
    MouseEvent wheelEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys(),
            1, 0, 0, 0, 0, mesh, mesh, Time(200), point, Time(100), 0, false);
    MouseWheelDetails wheel {};
    wheel.deltaY = -0.7f;
    const int previous = processor.revision();
    mesh->mouseWheelMove(wheelEvent, wheel);
    const auto edited = savedMesh();
    if (edited.slices.size() != 4 || std::abs(edited.slices[1].time - 0.3f) > 0.001f
            || edited.slices[1].sharpness[4] >= 0.2f || edited.slices[1].db[4] < 7 || edited.slices[1].db[8] > -14) {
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
    drag(*mesh, { 210, 42 }, { 210, 42 }, ModifierKeys::rightButtonModifier);
    if (savedMesh().slices.size() != 3) {
        return false;
    }
    processor.setStateInformation(state.getData(), (int) state.getSize());
    return savedMesh().slices == edited.slices && choose(plot, "gain")
            && choose(plot, "natural") && stored(processor).mode == TailEnvelope::Mode::Natural
            && choose(plot, "log");
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    if (!checkMesh()) {
        std::cerr << "Mesh filtering failed" << std::endl;
        return 7;
    }
    if (!checkScale(TailEnvelope::Mode::Log, 0.1f) || !checkScale(TailEnvelope::Mode::Linear, 0.505f)) {
        return 1;
    }
    std::unique_ptr<AudioProcessor> processor(createPluginFilter());
    processor->setRateAndBufferSizeDetails(48000, 512);
    processor->prepareToPlay(48000, 512);
    std::unique_ptr<AudioProcessorEditor> editor(processor->createEditor());
    auto* plot = editor->findChildWithID("tail");
    auto& reverb = dynamic_cast<Processor&>(*processor);
    for (int i = 0; i < 500 && reverb.revision() == 0; ++i) {
        Thread::sleep(10);
    }
    if (!plot || !checkImages(*editor, *plot, argc > 1 ? File(argv[1]) : File())) {
        return 2;
    }
    // The default ramp runs from 0 to -40 dB on a 48 dB axis.
    drag(*plot, { 112, 70 }, { 100, 87 });
    if (stored(*processor).points.front().bend.straight()) {
        return 3;
    }
    drag(*plot, { 389, 118 }, { 410, 100 });
    drag(*plot, { 182, 90 }, { 170, 110 });
    if (std::abs(reverb.state.getRawParameterValue("body")->load() + 15.f) > 0.1f) {
        return 4;
    }
    MemoryBlock state;
    processor->getStateInformation(state);
    drag(*plot, { 410, 100 }, { 410, 100 }, ModifierKeys::rightButtonModifier);
    if (stored(*processor).points.size() != 3 || !choose(*plot, "linear")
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
