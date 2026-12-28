#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include <App/Settings.h>
#include <App/SingletonAccessor.h>
#include <App/VertexSizeListener.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/PanelDirtyState.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceFixture.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"

namespace {

using Fixture = OriginalSurfaceAuthoring::Fixture;
using Kind = SurfaceAuthoringTrace::Kind;

void receipt(const char* name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_VERTEX_POINT_SIZE_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_VERTEX_POINT_SIZE_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalVertexPointSize " << name << " bytes=" << bytes << '\n';
}

struct ResizeObserver final : SingletonAccessor, VertexSizeListener {
    ResizeObserver() : SingletonAccessor(nullptr, "OriginalPointSizeObserver") {}
    void vertexSizeChanged() override { ++calls; }
    std::uint64_t calls {};
};

void choose(SingletonRepo& repo, int size) {
    const int id = size == 1 ? 16 : size == 2 ? 17 : 18;
    repo.get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(id, SynthMenuBarModel::ViewMenu);
}

juce::var menuFacts(SingletonRepo& repo, const ResizeObserver& observer) {
    auto& settings = repo.get<Settings>("Settings");
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    const auto menu = repo.get<SynthMenuBarModel>("SynthMenuBarModel").getMenuForIndex(SynthMenuBarModel::ViewMenu, "View");
    juce::PopupMenu::MenuItemIterator iterator(menu, false);
    juce::Array<juce::var> rows;
    juce::String previous;
    bool found {};
    while (iterator.next()) {
        const auto& item = iterator.getItem();
        if (item.text == "Vertex Point Size") {
            REQUIRE(previous == "Displayed Processing Stage");
            REQUIRE(item.subMenu != nullptr);
            REQUIRE(item.isEnabled);
            juce::PopupMenu::MenuItemIterator leaves(*item.subMenu, false);
            constexpr std::array<int, 3> ids { 16, 17, 18 };
            constexpr std::array<int, 3> sizes { 1, 2, 4 };
            const std::array<const char*, 3> labels { "1x", "2x", "4x" };
            for (std::size_t index = 0; index < ids.size(); ++index) {
                REQUIRE(leaves.next());
                const auto& leaf = leaves.getItem();
                REQUIRE(leaf.itemID == ids[index]);
                REQUIRE(leaf.text == labels[index]);
                REQUIRE(leaf.isEnabled);
                REQUIRE_FALSE(leaf.isSeparator);
                REQUIRE(leaf.commandManager == nullptr);
                REQUIRE(leaf.shortcutKeyDescription.isEmpty());
                REQUIRE(leaf.isTicked == (settings.getGlobalSettingValue(AppSettings::PointSizeScale) == sizes[index]));
                juce::DynamicObject::Ptr row = new juce::DynamicObject();
                row->setProperty("id", leaf.itemID);
                row->setProperty("label", leaf.text);
                row->setProperty("checked", leaf.isTicked);
                row->setProperty("enabled", leaf.isEnabled);
                row->setProperty("shortcut", leaf.shortcutKeyDescription);
                rows.add(juce::var(row.get()));
            }
            REQUIRE_FALSE(leaves.next());
            REQUIRE(iterator.next());
            REQUIRE(iterator.getItem().text == "Detail Reduction");
            found = true;
            break;
        }
        previous = item.text;
    }
    REQUIRE(found);
    const int raw = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    auto& graphics = repo.get<MiscGraphics>("MiscGraphics");
    auto* font = graphics.getAppropriateFont(raw);
    REQUIRE(font != nullptr);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("label", "Vertex Point Size");
    result->setProperty("rows", rows);
    result->setProperty("raw", raw);
    result->setProperty("fontHeight", font->getHeight());
    result->setProperty("fallbackFont", font == graphics.getSilkscreen());
    result->setProperty("resizeCallbacks", juce::int64(observer.calls));
    result->setProperty("dirty", watch.getHaveEdited());
    result->setProperty("canUndo", watch.getUndoManager().canUndo());
    result->setProperty("canRedo", watch.getUndoManager().canRedo());
    result->setProperty("undo", watch.getUndoManager().getUndoDescription());
    result->setProperty("redo", watch.getUndoManager().getRedoDescription());
    return juce::var(result.get());
}

struct Preferences {
    Preferences() : document("Plugin") {
        const juce::String xml("<SettingsDocument><Settings PointSizeScale=\"3\"/></SettingsDocument>");
        REQUIRE(file.getFile().replaceWithText(xml));
        auto body = juce::XmlDocument::parse(xml);
        REQUIRE(body != nullptr);
        document.addChildElement(body.release());
    }

    void read(Settings& settings) {
        settings.createSettingsFile(file.getFile().getFullPathName());
        settings.readGlobalSettings(&document);
    }

    juce::TemporaryFile file;
    juce::XmlElement document;
};

juce::var paintFacts(Fixture& fixture) {
    fixture.paint();
    juce::Array<juce::var> points;
    juce::Array<juce::var> textures;
    for (const auto& command : fixture.recorder.commands) {
        if (command.kind == Kind::Points) {
            juce::DynamicObject::Ptr pass = new juce::DynamicObject();
            pass->setProperty("diameter", command.pointSize);
            pass->setProperty("count", int(command.positions.size()));
            pass->setProperty("colour", juce::Array<juce::var> {
                command.first.v[0], command.first.v[1], command.first.v[2], command.first.v[3]
            });
            points.add(juce::var(pass.get()));
        } else if (command.kind == Kind::Texture) {
            juce::DynamicObject::Ptr texture = new juce::DynamicObject();
            texture->setProperty("role", command.textureRole);
            texture->setProperty("width", command.target.getWidth());
            texture->setProperty("height", command.target.getHeight());
            textures.add(juce::var(texture.get()));
        }
    }
    REQUIRE(points.size() >= 3);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("points", points);
    result->setProperty("textures", textures);
    result->setProperty("scalePending", fixture.surface.isDirty(PanelDirtyState::Flag::StaticVisual));
    result->setProperty("tagPending", fixture.surface.isDirty(PanelDirtyState::Flag::Resource));
    return juce::var(result.get());
}

std::array<std::uint64_t, 3> updateWork(const Fixture& fixture) {
    std::array<std::uint64_t, 3> result {};
    for (const auto& source : fixture.work) {
        result[0] += source.updates;
        result[1] += source.reductions;
        result[2] += source.restores;
    }
    return result;
}

}

TEST_CASE("Original Vertex Point Size menu changes registered resize callbacks without dirtying real Delay history",
          "[cycle][original-vertex-point-size][menu][history]") {
    ColdBootstrapProof::PrivateHome home;
    ResizeObserver observer;
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    repo.addExternal(&observer);
    repo.get<Updater>("Updater").setThrottling(false, 0);
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    watch.reset();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalVertexPointSize.menu.v1");
    result->setProperty("default", menuFacts(repo, observer));
    auto& group = repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double original = knob->getValue();
    group.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    group.sliderDragEnded(knob);
    const auto invoke = [&](int id) {
        REQUIRE(repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager().invoke(
                juce::ApplicationCommandTarget::InvocationInfo(id), false));
    };
    invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == original);
    REQUIRE_FALSE(watch.getHaveEdited());
    const auto redo = watch.getUndoManager().getRedoDescription();
    juce::Array<juce::var> choices;
    for (const int size : { 2, 4, 1 }) {
        const auto calls = observer.calls;
        choose(repo, size);
        REQUIRE(observer.calls == calls + 1);
        REQUIRE_FALSE(watch.getHaveEdited());
        REQUIRE(watch.getUndoManager().getRedoDescription() == redo);
        choices.add(menuFacts(repo, observer));
        choose(repo, size);
        REQUIRE(observer.calls == calls + 1);
        REQUIRE_FALSE(watch.getHaveEdited());
        REQUIRE(watch.getUndoManager().getRedoDescription() == redo);
        choices.add(menuFacts(repo, observer));
    }
    result->setProperty("choicesAndRepeats", choices);
    invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::PointSizeScale) == 1);
    result->setProperty("delayRedone", menuFacts(repo, observer));
    Preferences preferences;
    preferences.read(repo.get<Settings>("Settings"));
    REQUIRE(repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::PointSizeScale) == 3);
    REQUIRE(repo.get<MiscGraphics>("MiscGraphics").getAppropriateFont(3)
            == repo.get<MiscGraphics>("MiscGraphics").getSilkscreen());
    result->setProperty("unsupportedRaw", menuFacts(repo, observer));
    // Field-codec control only. The full Cycle-host preferences writer has an
    // independently recorded unnamed-global-key defect; do not mask it here.
    Settings codec(nullptr);
    codec.initialiseSettings();
    preferences.read(codec);
    codec.saveGlobalSettings(&preferences.document);
    Settings restored(nullptr);
    restored.initialiseSettings();
    preferences.read(restored);
    REQUIRE(restored.getGlobalSettingValue(AppSettings::PointSizeScale) == 3);
    result->setProperty("registeredFieldCodecRoundtrip", restored.getGlobalSettingValue(AppSettings::PointSizeScale));
    receipt("vertex-point-size-menu-v1.json", juce::var(result.get()));
}

TEST_CASE("Original registered point-size callbacks update actual point passes fonts and queued scale artwork",
          "[cycle][original-vertex-point-size][paint][callbacks]") {
    ColdBootstrapProof::PrivateHome home;
    ResizeObserver observer;
    Fixture fixture("Cello", OriginalSurfaceAuthoring::Domain::Time, Vertex::Time);
    fixture.repo.addExternal(&observer);
    const auto& pairs = fixture.input.getInterceptPairs();
    REQUIRE_FALSE(pairs.empty());
    const Vertex2 endpoint(pairs.front());
    fixture.input.mouseEnter(fixture.pointer(fixture.input, endpoint, 0));
    fixture.input.mouseMove(fixture.pointer(fixture.input, endpoint, 0));
    fixture.input.mouseDown(fixture.pointer(fixture.input, endpoint, juce::ModifierKeys::leftButtonModifier));
    fixture.input.mouseUp(fixture.pointer(fixture.input, endpoint, 0));
    fixture.settle();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalVertexPointSize.paint.v1");
    result->setProperty("scope", "Actual CPU toolkit submissions; no GL upload or font antialiasing claim");
    result->setProperty("default", paintFacts(fixture));
    const auto work = updateWork(fixture);
    const auto snapshot = fixture.input.rasterizerSnapshot();
    const auto current = fixture.input.state.currentVertex;
    const auto selected = fixture.input.getSelected();
    const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    juce::Array<juce::var> choices;
    constexpr std::array<int, 3> sizes { 2, 4, 1 };
    constexpr std::array<float, 3> heights { 12.f, 16.f, 7.4f };
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        const auto calls = observer.calls;
        choose(fixture.repo, sizes[index]);
        REQUIRE(observer.calls == calls + 1);
        REQUIRE(fixture.surface.isDirty(PanelDirtyState::Flag::StaticVisual));
        REQUIRE(fixture.surface.isDirty(PanelDirtyState::Flag::Resource));
        REQUIRE_FALSE(fixture.surface.isDirty(PanelDirtyState::Flag::SurfaceCache));
        REQUIRE(fixture.repo.get<MiscGraphics>("MiscGraphics").getAppropriateFont(sizes[index])->getHeight() == heights[index]);
        juce::DynamicObject::Ptr phase = new juce::DynamicObject();
        phase->setProperty("menu", menuFacts(fixture.repo, observer));
        phase->setProperty("paint", paintFacts(fixture));
        REQUIRE_FALSE(fixture.surface.isDirty(PanelDirtyState::Flag::StaticVisual));
        REQUIRE_FALSE(fixture.surface.isDirty(PanelDirtyState::Flag::Resource));
        choose(fixture.repo, sizes[index]);
        REQUIRE(observer.calls == calls + 1);
        REQUIRE_FALSE(fixture.surface.isDirty(PanelDirtyState::Flag::StaticVisual));
        REQUIRE_FALSE(fixture.surface.isDirty(PanelDirtyState::Flag::Resource));
        phase->setProperty("repeat", menuFacts(fixture.repo, observer));
        choices.add(juce::var(phase.get()));
    }
    result->setProperty("choices", choices);
    Preferences preferences;
    preferences.read(fixture.repo.get<Settings>("Settings"));
    // Synchronize the loaded preference through the real public listener route;
    // raw 3 is not an accepted menu choice.
    fixture.repo.resizeVertices();
    result->setProperty("unsupportedRawAfterRegisteredResize", paintFacts(fixture));
    result->setProperty("unsupportedMenu", menuFacts(fixture.repo, observer));
    REQUIRE(updateWork(fixture) == work);
    const auto after = fixture.input.rasterizerSnapshot();
    REQUIRE(&after.intercepts() == &snapshot.intercepts());
    REQUIRE(after.waveY().get() == snapshot.waveY().get());
    REQUIRE(fixture.input.state.currentVertex == current);
    REQUIRE(fixture.input.getSelected() == selected);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    receipt("vertex-point-size-paint-v1.json", juce::var(result.get()));
}
