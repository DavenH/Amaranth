#include "../reverb/Impulse.h"
#include "../reverb/Session.h"

using namespace Effects;

static bool checkImpulseEdits() {
    TailImpulse cached;
    TailDesign designs[2];
    designs[0].mesh = TailMesh::sweep(300, 6000, 1.5f, -10);
    designs[1].mesh = TailMesh::sweep(8000, 500, 1.5f, -15);
    TailTiming timing[2] { { 12, 30, { 0, -9, -37 } }, { 18, 50, { 0, -6, -24 } } };
    AudioBuffer<float> actual, expected;
    auto matches = [&](bool linked, unsigned seed, float cut, double rate, float length) {
        cached.render(actual, rate, length, seed, cut, designs, timing, linked);
        TailImpulse().render(expected, rate, length, seed, cut, designs, timing, linked);
        if (actual.getNumSamples() != expected.getNumSamples()) {
            return false;
        }
        for (int ch : { 0, 1 }) {
            actual.addFrom(ch, 0, expected, ch, 0, actual.getNumSamples(), -1);
        }
        return actual.getMagnitude(0, actual.getNumSamples()) < 1.e-6f;
    };

    if (!matches(true, 3, 0.2f, 48000, 0.2f)) {
        return false;
    }
    timing[0].db[1] = -23;
    if (!matches(true, 3, 0.2f, 48000, 0.2f) || !matches(false, 3, 0.2f, 48000, 0.2f)) {
        return false;
    }
    designs[1].mesh.rails[2][0].db = -7;
    return matches(false, 3, 0.2f, 48000, 0.2f) && matches(true, 3, 0.2f, 48000, 0.2f)
            && matches(true, 7, 0.2f, 48000, 0.2f) && matches(true, 7, 0.4f, 48000, 0.2f)
            && matches(true, 7, 0.4f, 96000, 0.1f) && matches(false, 7, 0.4f, 44100, 0.4f);
}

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
        mesh.pin(i, 0.5f);
        mesh.rails[i].back().db = -12;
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
    for (int i = 0; i < mesh.size(); ++i) {
        for (int sample : { centre - 192, centre, centre + 192 }) {
            const int k = mesh.pin(i, (float) sample / frames);
            mesh.rails[i][k].db = sample == centre ? -18 : 0;
        }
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
    mesh.pin(4, 0.5f);
    auto& pole = mesh.rails[4][1];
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
    const int added = mesh.pin(4, 0.25f);
    const auto& halfway = mesh.rails[4][added];
    if (std::abs(halfway.phase - 425.f / 900) > 0.001f || halfway.db != 7.5f) {
        return false;
    }
    while (mesh.removePoint(1)) {}
    const int k = mesh.pin(0, 0.25f);
    mesh.rails[0][k].db = 12;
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

static Component* find(Component& parent, const String& id) {
    for (auto* child : parent.getChildren()) {
        if (child->getComponentID() == id) {
            return child;
        }
        if (auto* match = find(*child, id)) {
            return match;
        }
    }
    return nullptr;
}

static bool choose(Component& parent, const String& id) {
    auto* button = dynamic_cast<Button*>(find(parent, id));
    if (button && button->isEnabled()) {
        const auto centre = parent.getLocalPoint(button, button->getLocalBounds().getCentre());
        if (parent.getComponentAt(centre) == button) {
            button->onClick();
            return true;
        }
    }
    std::cerr << "Inactive or obscured button " << id << std::endl;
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
    auto& processor = dynamic_cast<Processor&>(*editor.getAudioProcessor());
    auto saved = [&](bool right = false) {
        auto tree = savedTree(processor);
        return TailMesh::load((right ? tree.getChildWithName("Right") : tree).getChildWithName("TailMesh"));
    };
    auto* mesh = find(plot, "tailMesh");
    auto* gain = find(plot, "tailGain");
    const auto map = capture("Rails");
    if (!mesh || !gain || !mesh->isVisible() || !choose(editor, "spectrum")) {
        return false;
    }
    const auto spectrum = capture("Spectrogram");
    if (map.getPixelAt(1400, 285) == spectrum.getPixelAt(1400, 285) || !choose(editor, "base")) {
        return false;
    }
    auto* linked = find(editor, "linked");
    auto* leftButton = find(editor, "left");
    auto* rightButton = find(editor, "right");
    if (!linked || !leftButton || !rightButton || linked->getWidth() < 2 * leftButton->getWidth()
            || rightButton->getWidth() != leftButton->getWidth()) {
        return false;
    }
    const auto initial = saved();
    const auto& low = initial.rails[3];
    auto pos = [](const TailMesh::Pole& p) {
        return Point<float>(51 + 741 * p.time, 230 - 158 * p.phase);
    };
    const auto grip = Amaranth::ControlCurve::grip(pos(low.front()), pos(low.back()), low.front().bend);
    drag(*mesh, grip, grip.translated(25, 20));
    auto edited = saved();
    if (edited.rails[3][0].bend == low[0].bend || !(edited.rails[3][0].bend == edited.rails[4][0].bend)) {
        std::cerr << "Linked bend failed" << std::endl;
        return false;
    }
    auto end = pos(low.back());
    drag(*mesh, end, end.translated(0, -15));
    edited = saved();
    if (std::abs(edited.rails[4][1].phase - initial.rails[4][1].phase - 15.f / 158) > 0.0001f
            || !choose(editor, "pairNext")) {
        return false;
    }
    end = pos(edited.rails[3][1]);
    drag(*mesh, end, end.translated(0, 10));
    if (saved().rails[4] != edited.rails[4]) {
        return false;
    }
    drag(*mesh, { 240, 146 }, { 370, 146 });
    capture("Edited");
    const auto before = saved();
    if (!choose(editor, "timePoint")) {
        return false;
    }
    edited = saved();
    if (edited.rails[3].size() != 3 || edited.rails[4].size() != 2) {
        return false;
    }
    for (int i = 0; i <= 100; ++i) {
        if (std::abs(edited.at(3, i / 100.f).phase - before.at(3, i / 100.f).phase) > 0.0001f) {
            return false;
        }
    }
    const auto point = pos(edited.rails[3][1]);
    drag(*mesh, point, point.translated(54, -4));
    if (saved().rails[3][1].time < edited.rails[3][1].time + 0.05f) {
        return false;
    }
    capture("Mesh");
    if (!choose(editor, "timePoint") || saved().rails[3].size() != 2 || !choose(editor, "right")) {
        return false;
    }
    const auto left = saved();
    end = pos(left.rails[3].back());
    drag(*mesh, end, end.translated(0, -4));
    Thread::sleep(80);
    Timer::callPendingTimersSynchronously();
    capture("Stereo");
    if (saved().rails != left.rails || saved(true).rails == left.rails) {
        return false;
    }
    const auto moving = saved(true);
    drag(*mesh, { 345, 145 }, { 345, 145 });
    const float cursor = (345.f - 51) / 741;
    const auto vertex = moving.at(3, cursor);
    const Point<float> from(51 + vertex.phase * (mesh->getWidth() - 77),
            287 + (18 - vertex.db) * (mesh->getHeight() - 315) / 36);
    const auto to = from.translated(-15, -14);
    drag(*mesh, from, to);
    drag(*mesh, to, to.translated(0, -24), ModifierKeys::leftButtonModifier | ModifierKeys::altModifier);
    const auto reshaped = saved(true).at(3, cursor);
    if (reshaped.db <= vertex.db || reshaped.phase >= vertex.phase || reshaped.sharpness == vertex.sharpness) {
        std::cerr << "Direct EQ gestures failed" << std::endl;
        return false;
    }
    const Point<float> extra(188, 345);
    drag(*mesh, extra, extra);
    if (saved(true).size() != left.size() + 1) {
        return false;
    }
    drag(*mesh, extra, extra, ModifierKeys::rightButtonModifier);
    if (saved(true).size() != left.size() || !choose(editor, "gain")) {
        return false;
    }
    capture("Density");
    if (!choose(editor, "zoomAttack")) {
        return false;
    }
    capture("Attack");
    const Point<float> foot(101, 464), crest(500, 119);
    const auto elbow = Amaranth::ControlCurve::grip(foot, crest, TailDesign().onset);
    drag(*gain, elbow, elbow.translated(40, -20));
    const auto modified = TailDesign::load(savedTree(processor).getChildWithName("Right"));
    if (modified.onset == TailDesign().onset) {
        std::cerr << "Onset grip failed" << std::endl;
        return false;
    }
    auto param = [&](const char* name) { return processor.state.getRawParameterValue(name)->load(); };
    drag(*gain, { 500, 119 }, { 600, 133 });
    if (param("attackRight") < 110 || std::abs(param("attack") - 96) > 0.01f || param("earlyRight") >= -1) {
        std::cerr << "Attack " << param("attackRight") << ", early " << param("earlyRight") << std::endl;
        return false;
    }
    drag(*gain, { 101, 464 }, { 151, 464 });
    if (param("preDelayRight") < 22 || !choose(editor, "full") || !choose(editor, "linear")) {
        return false;
    }
    Thread::sleep(80);
    Timer::callPendingTimersSynchronously();
    auto* attack = dynamic_cast<Slider*>(editor.getComponentAt(575, editor.getHeight() - 40));
    if (!attack || std::abs(attack->getValue() - param("attackRight")) > 0.01f) {
        std::cerr << "Right dial not attached" << std::endl;
        return false;
    }
    MemoryBlock state;
    processor.getStateInformation(state);
    const auto right = saved(true);
    processor.compare();
    processor.setCurrentProgram(0);
    processor.compare();
    if (saved(true).rails != right.rails || saved().rails != left.rails) {
        return false;
    }
    processor.setStateInformation(state.getData(), (int) state.getSize());
    auto recalled = TailDesign::load(savedTree(processor).getChildWithName("Right"));
    if (!(recalled.onset == modified.onset) || recalled.curve.mode != TailEnvelope::Mode::Linear) {
        return false;
    }
    if (saved(true).rails != right.rails || saved().rails != left.rails || param("attackRight") < 110) {
        return false;
    }
    if (folder.isDirectory()) {
        folder.getChildFile("Mesh.bin").replaceWithData(state.getData(), state.getSize());
    }
    return true;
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

static bool checkStereoImpulse(Processor& processor) {
    // A split preset must preserve the independent onset and gain curves all
    // the way through preparation, normalization and convolution.
    for (int i = 0; i < processor.getNumPrograms(); ++i) {
        if (processor.getProgramName(i) == "Stereo bloom") {
            processor.setCurrentProgram(i);
        }
    }
    processor.state.getParameter("mix")->setValueNotifyingHost(1);
    constexpr int frames = 512;
    processor.setRateAndBufferSizeDetails(48000, frames);
    processor.prepareToPlay(48000, frames);
    AudioBuffer<float> audio(2, frames);
    MidiBuffer midi;
    int first[] { -1, -1 };
    for (int block = 0; block < 8; ++block) {
        audio.clear();
        if (!block) {
            audio.setSample(0, 0, 1);
            audio.setSample(1, 0, 1);
        }
        processor.processBlock(audio, midi);
        for (int c = 0; c < 2; ++c) {
            for (int j = 0; j < frames && first[c] < 0; ++j) {
                if (std::abs(audio.getSample(c, j)) > 1.e-7f) {
                    first[c] = frames * block + j;
                }
            }
        }
    }
    processor.releaseResources();
    std::cout << "Stereo wet onset " << first[0] << ", " << first[1] << std::endl;
    return std::abs(first[0] - 576) <= 3 && std::abs(first[1] - 1776) <= 3;
}

static bool checkLegacy(Processor& p) {
    p.setCurrentProgram(0);
    auto old = savedTree(p);
    for (int i = old.getNumChildren(); --i >= 0;) {
        const auto item = old.getChild(i);
        if (item["id"].toString().endsWith("Right") || item.hasType("TailMesh")) {
            old.removeChild(item, nullptr);
        }
    }
    auto room = old.getChildWithProperty("id", "preDelay");
    room.setProperty("id", "room", nullptr);
    room.setProperty("value", 50, nullptr);
    auto damping = old.getChildWithProperty("id", "attack");
    damping.setProperty("id", "damping", nullptr);
    damping.setProperty("value", 30, nullptr);
    ValueTree mesh("TailMesh");
    for (int i : { 0, 1 }) {
        ValueTree slice("Slice", { { "time", i } });
        for (int band : { 0, 1, 2 }) {
            slice.appendChild(ValueTree("Band", { { "phase", band * 0.5 }, { "db", band == 1 ? 5 : 0 },
                    { "sharpness", 0.5 } }), nullptr);
        }
        mesh.appendChild(slice, nullptr);
    }
    old.appendChild(mesh, nullptr);
    TemporaryFile file(".amfx");
    if (!old.createXml()->writeTo(file.getFile()) || !p.loadPreset(file.getFile())) {
        return false;
    }
    auto result = TailMesh::load(savedTree(p).getChildWithName("TailMesh"));
    return result.size() == 3 && result.at(1, 0.5f).db == 5 && result.at(2, 1).db < -10
            && std::abs(p.state.getRawParameterValue("preDelay")->load() - 4.7f) < 0.1f;
}

static bool checkSession(Processor& processor) {
    TailState tail;
    TailSession session(processor, tail);
    session.select(1);
    session.begin(TailSession::Edit::Mesh);
    auto& mesh = tail.current().mesh;
    mesh.rails[3][0].db = 12;
    session.finish();
    session.link(1);
    if (!tail.linked || tail.current().mesh.at(3, 0).db != 12) {
        return false;
    }
    session.undo(false);
    if (tail.linked || tail.channels[0].mesh.at(3, 0).db != 0 || tail.side() != 1) {
        return false;
    }
    session.undo(true);
    return tail.linked && tail.current().mesh.at(3, 0).db == 12;
}

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    if (!checkImpulseEdits() || !checkMesh() || !checkBetweenHops() || !checkMovingPeak()) {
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
    editor.reset();
    processor->releaseResources();
    if (!checkStereoImpulse(reverb) || !checkLegacy(reverb) || !checkSession(reverb)) {
        std::cerr << "Stereo or legacy state failed" << std::endl;
        return 10;
    }
    std::cout << "Mesh filtering, views, scale, drag, bend, insertion, deletion and recall passed" << std::endl;
}
