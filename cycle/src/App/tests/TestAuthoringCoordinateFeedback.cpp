#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Vertex.h>
#include <Design/Updating/Updater.h>
#include <Inter/MorphPositioner.h>
#include <Inter/UndoableActions.h>
#include <UI/Panels/Texture.h>
#include <UI/Presentation/ConsoleState.h>

#include "Support/CycleTestHarness.h"
#include "../CycleMeshLibraryConfig.h"
#include "../GraphicProductsSource.h"
#include "../GuideCurveGraphicSource.h"
#include "../TimeGraphicSource.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/Panels/Console.h"
#include "../../UI/Panels/PlaybackPanel.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VisualDsp.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

struct TextureAccess : Panel {
    static auto member() { return &TextureAccess::grabTex; }
};

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct ConsoleStateAccess {
    using Type = ConsoleState Console::*;
    friend Type member(ConsoleStateAccess);
};

template struct PrivateRead<ConsoleStateAccess, &Console::consoleState>;

class ObservedConsole final : public IConsole {
public:
    struct Write {
        juce::String text;
        int priority;
    };

    ObservedConsole(SingletonRepo& repo, Console& original) :
            IConsole (&repo, "AuthoringCoordinateObserver")
        ,   original (original) {}

    void write(const juce::String& text, int priority) override {
        writes.push_back({ text, priority });
        original.write(text, priority);
    }
    void setKeys(const juce::String& value) override { original.setKeys(value); }
    void setMouseUsage(const MouseUsage& value) override { original.setMouseUsage(value); }
    void reset() override { original.reset(); }
    ConsoleState::Snapshot snapshot() const { return (original.*member(ConsoleStateAccess {})).snapshot(); }
    const Write& last() const {
        REQUIRE_FALSE(writes.empty());
        return writes.back();
    }

    Console& original;
    std::vector<Write> writes;
    std::size_t captured {};
};

class SelectionTexture final {
public:
    explicit SelectionTexture(Panel& panel) :
            panel    (panel)
        ,   previous (panel.*TextureAccess::member()) {
        if (previous == nullptr) {
            panel.*TextureAccess::member() = &handle;
        }
    }
    ~SelectionTexture() {
        if ((panel.*TextureAccess::member()) == &handle) {
            panel.*TextureAccess::member() = previous;
        }
    }

private:
    Texture handle;
    Panel& panel;
    Texture* previous;
};

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override { count += type == Update; }
    std::uint64_t count {};
};

struct Surface {
    Panel& panel;
    Interactor& input;
    juce::Component& canvas;

    juce::Point<int> pixel(float x, float y) const {
        return { juce::roundToInt(panel.sx(x)), juce::roundToInt(panel.sy(y)) };
    }
};

juce::MouseEvent pointer(Surface& surface, juce::Point<int> position,
                         juce::Point<int> start = {}, bool down = false, int keys = 0,
                         int button = juce::ModifierKeys::leftButtonModifier) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
             juce::ModifierKeys(keys | (down ? button : 0)),
             1.f, 0.f, 0.f, 0.f, 0.f, &surface.canvas, &surface.canvas, juce::Time(1),
             start.toFloat(), juce::Time(1), 1, down && position != start };
}

struct Fixture {
    explicit Fixture(bool realtime) :
            repo      (harness.getRepo())
        ,   timePanel (repo.get<Waveform2D>("Waveform2D"))
        ,   timeInput (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   guide     (repo.get<GuideCurvePanel>("GuideCurvePanel"))
        ,   console   (repo, repo.get<Console>("Console"))
        ,   previous  (repo.getConsolePtr()) {
        CycleMeshLibraryConfig::configure(repo.get<MeshLibrary>("MeshLibrary"));
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            auto& library = repo.get<MeshLibrary>("MeshLibrary");
            library.setCurrentIndex(LayerGroups::GroupTime, 0);
            library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(key) = 1;
            }
            timePanel.getComponent()->setSize(600, 260);
            guide.Panel::getComponent()->setSize(600, 260);
            auto& surface = repo.get<Waveform3D>("Waveform3D");
            surface.Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
            timePanel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            const float progress = repo.getMorphPosition().getMorphPosition()[Vertex::Time].getCurrentValue();
            repo.get<PlaybackPanel>("PlaybackPanel").setXAndUpdate(progress);
            guide.layerChanged();
            guide.rasterizeAllTables();
            repo.get<TimeRasterizer>("TimeRasterizer").setNoiseSeed(713);
            REQUIRE(GraphicProductsSource(repo).prepare(surface.getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            REQUIRE(TimeGraphicSource(repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            timeInput.performUpdate(Update);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        timeInput.clearSelectedAndCurrent();
        guide.clearSelectedAndCurrent();
        timeTexture = std::make_unique<SelectionTexture>(timePanel);
        guideTexture = std::make_unique<SelectionTexture>(guide);
        timeInput.AsyncUIUpdater::handleUpdateNowIfNeeded();
        guide.AsyncUIUpdater::handleUpdateNowIfNeeded();
        repo.get<TimeRasterizer>("TimeRasterizer").addListener(&rawTime);
        repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource").rasterizer().addListener(&rawGuide);
        repo.get<VisualDspUpdater>("VisualDspUpdater").getTimeProcessor()->addListener(&canonical);
        repo.get<EditWatcher>("EditWatcher").reset();
        repo.setConsole(&console);
    }

    ~Fixture() { repo.setConsole(previous); }

    Surface time() { return { timePanel, timeInput, *timePanel.getComponent() }; }
    Surface guideSurface() { return { guide, guide, *guide.Panel::getComponent() }; }
    float padding() const {
        return float(repo.get<AppConstants>("AppConstants").getRealAppConstant(Constants::GuideCurvePadding));
    }
    std::array<std::uint64_t, 6> counts() const {
        const auto& graphics = repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
        const auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        return { rawTime.count, rawGuide.count, canonical.count, graphics.counts().singleTables,
                 runtime.preparationCount(), runtime.waveformPreparationCount() };
    }

    // Original Updateable registrations have no removal operation.
    Updates rawTime;
    Updates rawGuide;
    Updates canonical;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    Waveform2D& timePanel;
    WaveformInter2D& timeInput;
    GuideCurvePanel& guide;
    ObservedConsole console;
    IConsole* previous;
    std::unique_ptr<SelectionTexture> timeTexture;
    std::unique_ptr<SelectionTexture> guideTexture;
};

void evidence(Fixture& fixture, Surface& surface, const juce::String& name) {
    auto& observed = fixture.console;
    const auto visible = observed.snapshot();
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(surface.input.layerType);
    bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime));
    bytes.writeInt(surface.input.state.actionState);
    bytes.writeInt(surface.input.state.values[PanelState::HighlitCorner]);
    const auto bounds = surface.panel.getViewportBounds();
    const auto zoom = surface.panel.getZoomPanel()->rect;
    auto& playback = fixture.repo.get<PlaybackPanel>("PlaybackPanel");
    for (const float value : { surface.input.state.currentMouse.x, surface.input.state.currentMouse.y,
            fixture.padding(), playback.getX(), float(bounds.width), float(bounds.height), float(bounds.paddingLeft),
            float(bounds.paddingRight), float(bounds.verticalPadding), zoom.x, zoom.y, zoom.w, zoom.h }) {
        bytes.writeFloat(value);
    }
    bytes.writeInt(int(observed.writes.size() - observed.captured));
    juce::Array<juce::var> attempts;
    for (; observed.captured < observed.writes.size(); ++observed.captured) {
        const auto& write = observed.writes[observed.captured];
        bytes.writeString(write.text);
        bytes.writeInt(write.priority);
        juce::DynamicObject::Ptr row = new juce::DynamicObject();
        row->setProperty("text", write.text);
        row->setProperty("priority", write.priority);
        attempts.add(juce::var(row.get()));
    }
    bytes.writeString(visible.text);
    bytes.writeString(visible.keys);
    bytes.writeInt(visible.priority);
    for (const bool value : { visible.usage.left, visible.usage.right, visible.usage.scroll, visible.usage.middle }) {
        bytes.writeBool(value);
    }
    for (const auto count : fixture.counts()) {
        bytes.writeInt64(static_cast<juce::int64>(count));
    }
    auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
    const juce::ScopedLock gate(visual.getCalculationLock());
    const auto& columns = visual.getTimeColumns();
    bytes.writeInt(int(columns.size()));
    // Metadata only: record the original override's index, never recompute its
    // interpolation or formatted text in the independent oracle.
    const int index = columns.size() < 2 ? -1
            : juce::jlimit(0, int(columns.size()) - 2, int(playback.getX() * (columns.size() - 1)));
    bytes.writeInt(index);
    if (index >= 0) {
        const auto& column = columns[static_cast<std::size_t>(index)];
        bytes.writeInt(column.size());
        for (int sample = 0; sample < column.size(); ++sample) {
            bytes.writeFloat(column[sample]);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_AUTHORING_FEEDBACK_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    std::cout << "AuthoringFeedback " << name << " writes=" << attempts.size()
              << " displayed=" << visible.text << " priority=" << visible.priority << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_AUTHORING_FEEDBACK_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
        juce::DynamicObject::Ptr report = new juce::DynamicObject();
        report->setProperty("attempts", attempts);
        report->setProperty("displayed", visible.text);
        report->setProperty("priority", visible.priority);
        report->setProperty("keys", visible.keys);
        report->setProperty("columnCount", int(columns.size()));
        report->setProperty("originalReadoutColumn", index);
        REQUIRE(folder.getChildFile(name + ".json").replaceWithText(juce::JSON::toString(juce::var(report.get()))));
    }
}

void click(Surface& surface, juce::Point<int> point, int keys) {
    surface.input.mouseMove(pointer(surface, point));
    surface.input.mouseDown(pointer(surface, point, point, true, keys));
    surface.input.mouseUp(pointer(surface, point, point));
}

void boxFeedback(Fixture& fixture, Surface& surface, const juce::String& prefix) {
    REQUIRE(surface.input.selectionCorners.size() == 4);
    REQUIRE(fixture.console.snapshot().priority == IConsole::DefaultPriority);
    const auto quiet = fixture.counts();
    const auto centre = surface.input.finalSelection.getCentre();
    const auto previous = fixture.console.snapshot().text;
    fixture.console.captured = fixture.console.writes.size();
    surface.input.mouseMove(pointer(surface, centre));
    REQUIRE(fixture.console.last().text == "Dismiss with right click (without shift)");
    REQUIRE(fixture.console.last().priority == IConsole::CriticalPriority);
    REQUIRE(fixture.console.snapshot().text == previous);
    const auto hints = fixture.console.snapshot();
    REQUIRE(hints.keys == "a");
    REQUIRE(hints.usage.left);
    REQUIRE(hints.usage.middle);
    REQUIRE_FALSE(hints.usage.right);
    REQUIRE_FALSE(hints.usage.scroll);
    evidence(fixture, surface, prefix + "-box-interior-after-default");
    for (int iteration = 0; iteration < 16 && fixture.console.snapshot().priority != 10; ++iteration) {
        fixture.console.original.timerCallback();
    }
    REQUIRE(fixture.console.snapshot().priority == 10);
    surface.input.mouseMove(pointer(surface, centre));
    REQUIRE(fixture.console.snapshot().text == "Dismiss with right click (without shift)");
    evidence(fixture, surface, prefix + "-box-interior-after-idle");
    const auto edge = (surface.input.selectionCorners[0] + surface.input.selectionCorners[1]) * 0.5f;
    surface.input.mouseMove(pointer(surface, { juce::roundToInt(edge.x), juce::roundToInt(edge.y) }));
    REQUIRE(fixture.console.last().priority == IConsole::DefaultPriority);
    REQUIRE(fixture.console.last().text != "Dismiss with right click (without shift)");
    REQUIRE(fixture.console.snapshot().text == fixture.console.last().text);
    evidence(fixture, surface, prefix + "-box-edge");
    REQUIRE(fixture.counts() == quiet);
    // The storage retirement helper retains cached box pixels. Dismiss through
    // the actual selector action before starting an independent point gesture.
    surface.input.mouseMove(pointer(surface, centre));
    surface.input.mouseDown(pointer(surface, centre, centre, true, 0, juce::ModifierKeys::rightButtonModifier));
    surface.input.mouseUp(pointer(surface, centre, centre));
    REQUIRE(surface.input.getSelected().empty());
    REQUIRE(surface.input.selectionCorners.empty());
    evidence(fixture, surface, prefix + "-box-dismiss");
}

void dragFeedback(Fixture& fixture, Surface& surface, juce::Point<int> start, const juce::String& prefix) {
    surface.input.mouseEnter(pointer(surface, start));
    surface.input.mouseMove(pointer(surface, start));
    REQUIRE(surface.input.state.currentVertex != nullptr);
    REQUIRE_FALSE(surface.input.state.mouseFlags[PanelState::WithinReshapeThresh]);
    evidence(fixture, surface, prefix + "-hover");
    const auto before = fixture.console.writes.size();
    surface.input.mouseDown(pointer(surface, start, start, true));
    REQUIRE(fixture.console.writes.size() == before);
    REQUIRE(surface.input.state.actionState == PanelState::ClickSelecting);
    REQUIRE(surface.input.getSelected().size() == 1);
    evidence(fixture, surface, prefix + "-press");
    for (int move = 1; move <= 2; ++move) {
        const auto position = start.translated(move * 13, move == 1 ? -9 : -17);
        const auto writes = fixture.console.writes.size();
        surface.input.mouseDrag(pointer(surface, position, start, true));
        REQUIRE(fixture.console.writes.size() == writes + 1);
        REQUIRE(fixture.console.last().priority == IConsole::DefaultPriority);
        evidence(fixture, surface, prefix + "-move" + juce::String(move) + "-sync");
        const auto message = fixture.console.last().text;
        const auto published = fixture.console.writes.size();
        surface.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.console.writes.size() == published);
        REQUIRE(fixture.console.last().text == message);
        evidence(fixture, surface, prefix + "-move" + juce::String(move) + "-ui");
    }
    const auto end = start.translated(26, -17);
    surface.input.mouseUp(pointer(surface, end, start));
    REQUIRE(fixture.console.last().text == "Transform Vertices");
    evidence(fixture, surface, prefix + "-release-sync");
    surface.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
    juce::Array<const juce::UndoableAction*> actions;
    watcher.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(actions.getFirst()));
    REQUIRE(action != nullptr);
    const auto writes = fixture.console.writes.size();
    action->handleUpdateNowIfNeeded();
    REQUIRE(fixture.console.writes.size() == writes);
    evidence(fixture, surface, prefix + "-release-action");
    const auto visible = fixture.console.snapshot().text;
    surface.input.mouseExit(pointer(surface, { -1, -1 }));
    REQUIRE(fixture.console.writes.size() == writes);
    REQUIRE(fixture.console.snapshot().text == visible);
    evidence(fixture, surface, prefix + "-leave");
}

}

TEST_CASE("Original Time coordinate feedback retains canonical event latency endpoint clamp and box priority",
          "[cycle][original-authoring-feedback][time][console]") {
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        auto surface = fixture.time();
        const auto prefix = "time-rt" + juce::String(int(realtime));
        for (const int x : { 0, 206, 319 }) {
            click(surface, { x, 252 }, x == 0 ? 0 : juce::ModifierKeys::shiftModifier);
        }
        boxFeedback(fixture, surface, prefix);
        dragFeedback(fixture, surface, { 206, 252 }, prefix);
        fixture.repo.get<PlaybackPanel>("PlaybackPanel").setXAndUpdate(1.f);
        REQUIRE(fixture.repo.get<PlaybackPanel>("PlaybackPanel").getX() == 1.f);
        const auto position = surface.pixel(0.371f, 0.6f);
        surface.input.mouseEnter(pointer(surface, position));
        surface.input.mouseMove(pointer(surface, position));
        REQUIRE(fixture.console.last().text.contains(juce::String(L" \u03c0, ")));
        evidence(fixture, surface, prefix + "-progress-one");
    }
}

TEST_CASE("Original Guide coordinate feedback normalizes padding and retains real drag box and leave messages",
          "[cycle][original-authoring-feedback][guide][console]") {
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        auto surface = fixture.guideSurface();
        const auto prefix = "guide-rt" + juce::String(int(realtime));
        surface.input.mouseEnter(pointer(surface, surface.pixel(fixture.padding(), 0.6f)));
        surface.input.mouseMove(pointer(surface, surface.pixel(fixture.padding(), 0.6f)));
        REQUIRE(fixture.console.last().text == "0.00, 0.60");
        evidence(fixture, surface, prefix + "-padding-left");
        surface.input.mouseMove(pointer(surface, surface.pixel(1.f - fixture.padding(), 0.4f)));
        REQUIRE(fixture.console.last().text == "1.00, 0.40");
        evidence(fixture, surface, prefix + "-padding-right");
        auto* mesh = fixture.repo.get<MeshLibrary>("MeshLibrary").getCurrentMesh(LayerGroups::GroupGuideCurve);
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->getNumVerts() > 5);
        for (const int index : { 4, 5 }) {
            const auto* vertex = mesh->getVerts()[index];
            click(surface, surface.pixel(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]),
                    index == 4 ? 0 : juce::ModifierKeys::shiftModifier);
        }
        boxFeedback(fixture, surface, prefix);
        const auto* vertex = mesh->getVerts()[5];
        dragFeedback(fixture, surface, surface.pixel(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]), prefix);
    }
}
