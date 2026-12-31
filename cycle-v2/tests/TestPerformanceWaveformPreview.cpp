#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "Runtime/GraphPresentationModel.h"
#include "UI/CanvasChromePalette.h"
#include "UI/PerformanceWaveformPreview.h"

using namespace CycleV2;
using namespace juce;

TEST_CASE("Performance waveform blends into toolbar without an enclosing border",
        "[cycle-v2][ui][performance-waveform][waveform-chrome]") {
    ScopedJuceInitialiser_GUI gui;
    PerformanceWaveformPreview view;
    view.setSize(384, 50);
    const auto image = view.createComponentSnapshot(view.getLocalBounds());
    for (int x = 0; x < image.getWidth(); ++x) {
        REQUIRE(image.getPixelAt(x, 0) == CanvasChromePalette::dockSurface);
        REQUIRE(image.getPixelAt(x, image.getHeight() - 1) == CanvasChromePalette::dockSurface);
    }
    for (int y = 0; y < image.getHeight(); ++y) {
        REQUIRE(image.getPixelAt(0, y) == CanvasChromePalette::dockSurface);
        REQUIRE(image.getPixelAt(image.getWidth() - 1, y) == CanvasChromePalette::dockSurface);
    }
    ReferenceWaveformView reference;
    reference.setSize(384, 50);
    const auto referenceImage = reference.createComponentSnapshot(reference.getLocalBounds());
    REQUIRE(referenceImage.getPixelAt(0, 0) == CanvasChromePalette::border);
}

TEST_CASE("The keyboard waveform stays sharp over a soft symmetric black shadow",
        "[cycle-v2][ui][performance-waveform][waveform-chrome]") {
    ScopedJuceInitialiser_GUI gui;
    PerformanceWaveformPreview preview;
    preview.setSize(128, 64);
    preview.addToDesktop(ComponentPeer::windowIsTemporary);
    preview.setVisible(true);
    ReferenceWaveformView* waveform = nullptr;
    for (auto* child : preview.getChildren()) {
        if (auto* view = dynamic_cast<ReferenceWaveformView*>(child)) {
            waveform = view;
        }
    }
    REQUIRE(waveform != nullptr);

    // A constant bipolar envelope gives every column the same two edges.
    auto audio = std::make_shared<std::vector<float>>(4096, 0.5f);
    for (size_t i = 1; i < audio->size(); i += 2) {
        (*audio)[i] = -0.5f;
    }
    waveform->setSignal(audio);
    for (int attempt = 0; attempt < 200 && !bool(waveform->diagnostics()["ready"]); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    }
    REQUIRE(bool(waveform->diagnostics()["ready"]));
    const auto image = preview.createComponentSnapshot(preview.getLocalBounds());
    const auto background = CanvasChromePalette::dockSurface;
    const auto trace = waveform->traceBounds();
    for (const int x : { trace.getX() - 1, trace.getRight() }) {
        const int outward = x < trace.getX() ? -1 : 1;
        const auto near = image.getPixelAt(x, 32).getBrightness();
        const auto far = image.getPixelAt(x + 2 * outward, 32).getBrightness();
        REQUIRE(near > background.getBrightness() * 0.25f);
        REQUIRE(near < far);
        REQUIRE(far < background.getBrightness());
    }
    for (int x : { 16, 64, 112 }) {
        const auto centre = image.getPixelAt(x, 32);
        REQUIRE(centre.getRed() > centre.getBlue());
        REQUIRE(centre.getBrightness() > background.getBrightness());
        for (const int edge : { 15, 47 }) {
            const int direction = edge < 32 ? -1 : 1;
            const auto near = image.getPixelAt(x, edge + direction);
            const auto far = image.getPixelAt(x, edge + 3 * direction);
            REQUIRE(image.getPixelAt(x, edge).getBrightness() > near.getBrightness());
            REQUIRE(image.getPixelAt(x, edge - direction).getBrightness() > background.getBrightness());
            REQUIRE(near.getBrightness() < far.getBrightness());
            REQUIRE(far.getBrightness() < background.getBrightness());
            REQUIRE(image.getPixelAt(x, edge + 5 * direction) == background);
        }
    }
}

TEST_CASE("Sparse audio stays in density mode in the toolbar while a reference can show the line",
        "[cycle-v2][ui][performance-waveform][waveform][resolution]") {
    ScopedJuceInitialiser_GUI gui;
    auto audio = std::make_shared<std::vector<float>>(4096, 0.5f);
    std::fill_n(audio->begin(), 2048, -0.5f);
    for (const auto appearance : { ReferenceWaveformView::Appearance::Performance,
            ReferenceWaveformView::Appearance::Standard }) {
        ReferenceWaveformView view(appearance);
        view.setSize(550, 44);
        view.addToDesktop(ComponentPeer::windowIsTemporary);
        view.setVisible(true);
        view.setSignal(audio);
        for (int attempt = 0; attempt < 200 && !bool(view.diagnostics()["ready"]); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        const auto result = view.diagnostics();
        REQUIRE(bool(result["ready"]));
        const bool standard = appearance == ReferenceWaveformView::Appearance::Standard;
        REQUIRE(result["mode"].toString() == (standard ? "line" : "density"));
        REQUIRE(bool(result["filled"]) == standard);
    }
}

TEST_CASE("Performance waveform retains density through cursor updates and keeps the live density palette",
        "[cycle-v2][ui][performance-waveform][waveform][cache]") {
    ScopedJuceInitialiser_GUI gui;
    struct PaletteRestore {
        WaveformColourStyles::Style previous { WaveformColourStyles::current() };
        ~PaletteRestore() { WaveformColourStyles::setCurrent(previous); }
    } restore;
    GraphPresentationModel model;
    REQUIRE(model.refresh(NodeGraph::createDemoGraph(), 1));
    Component owner;
    PerformanceWaveformPreview view;
    owner.addAndMakeVisible(view);
    owner.setBounds(0, 0, 500, 50);
    view.setBounds(owner.getLocalBounds());
    owner.addToDesktop(ComponentPeer::windowIsTemporary);
    owner.setVisible(true);
    view.setSource(model.snapshot());
    const auto waitForImage = [&] {
        const auto deadline = Time::getMillisecondCounterHiRes() + 10000.;
        while (!(bool) view.diagnostics()["ready"] && Time::getMillisecondCounterHiRes() < deadline) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        REQUIRE((bool) view.diagnostics()["ready"]);
    };
    waitForImage();
    const auto before = view.diagnostics();
    REQUIRE((int) before["captureRequests"] == 1);
    REQUIRE(before["colourStyle"].toString() == "live-density");
    WaveformColourStyles::setCurrent(WaveformColourStyles::Style::Magenta);
    const auto painted = view.createComponentSnapshot(view.getLocalBounds());
    REQUIRE(painted.isValid());
    REQUIRE(view.diagnostics()["colourStyle"].toString() == "live-density");
    PlaybackCursorFrame frame;
    frame.timelineCount = 2;
    frame.timeline[0] = { 0.2f, -1.f };
    frame.timeline[1] = { 0.5f, 0.4f };
    for (int tick = 0; tick < 20; ++tick) {
        view.setSource(model.snapshot());
        frame.timeline[0].time += 0.01f;
        view.setPlaybackCursors(frame);
    }
    auto after = view.diagnostics();
    REQUIRE((int) after["cursorCount"] == 2);
    REQUIRE_FALSE((bool) after["cursorReleased"][0]);
    REQUIRE((bool) after["cursorReleased"][1]);
    const auto cursors = view.createComponentSnapshot(view.getLocalBounds());
    const auto trace = view.getLocalBounds().reduced(ReferenceWaveformView::shadowMargin, 0);
    const int releasedX = trace.getX() + roundToInt(
            (float) after["cursorPositions"][1] * (trace.getWidth() - 2.f) + 1.f);
    const auto releaseColour = cursors.getPixelAt(releasedX, view.getHeight() / 2);
    REQUIRE(releaseColour.getRed() > releaseColour.getBlue());
    REQUIRE((float) after["cursorPositions"][0] > 0.f);
    REQUIRE((float) after["cursorPositions"][1] > (float) after["cursorPositions"][0]);
    for (const char* count : { "captureRequests", "capturePublications", "sourceBuilds", "heatBuilds", "geometryBuilds" }) {
        REQUIRE((int) after[count] == (int) before[count]);
    }
    view.setPlaybackCursors({});
    REQUIRE((int) view.diagnostics()["cursorCount"] == 0);
    view.setSize(400, 50);
    waitForImage();
    after = view.diagnostics();
    REQUIRE((int) after["captureRequests"] == 1);
    REQUIRE((int) after["sourceBuilds"] == (int) before["sourceBuilds"]);
    REQUIRE((int) after["heatBuilds"] == (int) before["heatBuilds"]);

    auto changed = model.snapshot();
    changed.previewMidiNote += 12;
    view.setSource(changed);
    view.setSource(model.snapshot());
    const auto deadline = Time::getMillisecondCounterHiRes() + 10000.;
    while ((int) view.diagnostics()["capturePublications"] < 2
            && Time::getMillisecondCounterHiRes() < deadline) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    }
    REQUIRE((int) view.diagnostics()["captureRequests"] == 3);
    REQUIRE((int) view.diagnostics()["capturePublications"] == 2);
}
