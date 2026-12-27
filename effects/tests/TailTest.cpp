#include "../TailEditor.h"

using namespace Effects;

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

static TailEnvelope stored(AudioProcessor& processor) {
    MemoryBlock state;
    processor.getStateInformation(state);
    auto xml = AudioProcessor::getXmlFromBinary(state.getData(), (int) state.getSize());
    return TailEnvelope::load(ValueTree::fromXml(*xml).getChildWithName("Tail"));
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

static bool checkImages(Component& editor, Component& plot, const File& folder) {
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
    return changed > 200;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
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
    std::cout << "Tail scale, views, drag, bend, insertion, deletion and recall passed" << std::endl;
}
