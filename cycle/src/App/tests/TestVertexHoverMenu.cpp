#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Settings.h>
#include <UI/Presentation/PointOverlayPresentation.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceFixture.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"

namespace {

using Fixture = OriginalSurfaceAuthoring::Fixture;
using Domain = OriginalSurfaceAuthoring::Domain;
using Kind = SurfaceAuthoringTrace::Kind;

void receipt(const juce::String& name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_VERTEX_HOVER_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_VERTEX_HOVER_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalVertexHover " << name << " bytes=" << bytes << '\n';
}

void toggle(SingletonRepo& repo) {
    repo.get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(
            SynthMenuBarModel::VertsOnHover, SynthMenuBarModel::ViewMenu);
}

juce::var menuFacts(SingletonRepo& repo) {
    auto& settings = repo.get<Settings>("Settings");
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    const auto menu = repo.get<SynthMenuBarModel>("SynthMenuBarModel").getMenuForIndex(SynthMenuBarModel::ViewMenu, "View");
    constexpr std::array<int, 5> ids { 13, 8, 4, 0, 0 };
    const std::array<const char*, 5> labels {
        "Waveform waterfall", "Draw scales and tags", "Draw verts only on hover", "", "Time Surface Colour"
    };
    juce::Array<juce::var> rows;
    juce::PopupMenu::MenuItemIterator iterator(menu, false);
    for (std::size_t index = 0; index < ids.size(); ++index) {
        REQUIRE(iterator.next());
        const auto& item = iterator.getItem();
        REQUIRE(item.itemID == ids[index]);
        REQUIRE(item.text == labels[index]);
        REQUIRE(item.isSeparator == (index == 3));
        if (index == 2) {
            REQUIRE(item.isEnabled);
            REQUIRE(item.commandManager == nullptr);
            REQUIRE(item.shortcutKeyDescription.isEmpty());
            REQUIRE(item.isTicked == (settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 1));
        }
        juce::DynamicObject::Ptr row = new juce::DynamicObject();
        row->setProperty("id", item.itemID);
        row->setProperty("label", item.text);
        row->setProperty("checked", item.isTicked);
        row->setProperty("enabled", item.isEnabled);
        row->setProperty("separator", item.isSeparator);
        rows.add(juce::var(row.get()));
    }
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("rows", rows);
    result->setProperty("raw", settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover));
    result->setProperty("dirty", watch.getHaveEdited());
    result->setProperty("canUndo", watch.getUndoManager().canUndo());
    result->setProperty("canRedo", watch.getUndoManager().canRedo());
    result->setProperty("undo", watch.getUndoManager().getUndoDescription());
    result->setProperty("redo", watch.getUndoManager().getRedoDescription());
    return juce::var(result.get());
}

// Reuse the actual Panel::render visibility branches and existing leaf recorder.
// The normal diagnostic ablation excludes unrelated GL artwork/processed passes;
// this records overlay submissions, never an uploaded or rendered GL frame.
class OverlayPasses final {
public:
    OverlayPasses() :
            previous (juce::SystemStats::getEnvironmentVariable("CYCLE_PANEL_ABLATE", {}))
        ,   present  (std::getenv("CYCLE_PANEL_ABLATE") != nullptr) {
        set("background,baked-textures,pre-draw,curves,outline,post-curve,post-verts,scales,final-selection,pencil,selection-rect");
    }
    ~OverlayPasses() { set(present ? previous.toRawUTF8() : nullptr); }

private:
    static void set(const char* value) {
      #if JUCE_WINDOWS
        _putenv_s("CYCLE_PANEL_ABLATE", value != nullptr ? value : "");
      #else
        if (value != nullptr) {
            setenv("CYCLE_PANEL_ABLATE", value, 1);
        } else {
            unsetenv("CYCLE_PANEL_ABLATE");
        }
      #endif
    }
    juce::String previous;
    bool present;
};

template<class Element>
int indexOf(const std::vector<Element*>& storage, const Element* element) {
    const auto found = std::find(storage.begin(), storage.end(), element);
    return found == storage.end() ? -1 : int(found - storage.begin());
}

juce::var point(Vertex2 point) { return juce::Array<juce::var> { point.x, point.y }; }

juce::var paintFacts(Fixture& fixture, Interactor& owner) {
    OriginalSurfaceAuthoring::Recorder recorder;
    auto& panel = *owner.panel;
    struct Restore {
        Panel& panel;
        PanelRenderer* previous;
        ~Restore() { panel.setPanelRenderer(previous); }
    } restore { panel, panel.getPanelRenderer() };
    panel.setPanelRenderer(&recorder);
    OriginalSurfaceAuthoring::Resources resources(panel, recorder);
    {
        const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
        const juce::ScopedLock calculation(fixture.repo.get<VisualDsp>("VisualDsp").getCalculationLock());
        const GuideCurveProvider::ScopedAccess access(fixture.repo.getGuideCurveProviderPtr());
        panel.render();
    }
    int authoredPoints {};
    int railPoints {};
    int strokes {};
    for (const auto& command : recorder.commands) {
        if (command.kind == Kind::Points) {
            const bool authored = command.first == Color(0.f, 0.f, 0.f) || command.first == Color(1.f, 1.f, 1.f)
                    || command.first == Color(1.f, 0.8f, 0.f) || command.first == Color(0.8f, 0.f, 0.55f);
            authoredPoints += authored;
            railPoints += !authored;
        }
        strokes += command.kind == Kind::Line || command.kind == Kind::Strip || command.kind == Kind::Gradient;
    }
    auto* mesh = owner.getMesh();
    REQUIRE(mesh != nullptr);
    juce::Array<juce::var> selected;
    for (const auto* vertex : owner.getSelected()) {
        selected.add(indexOf(mesh->getVerts(), vertex));
    }
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("source", owner.getName());
    result->setProperty("raw", fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover));
    result->setProperty("mouseOver", owner.state.mouseFlags[PanelState::MouseOver]);
    result->setProperty("currentVertex", indexOf(mesh->getVerts(), owner.state.currentVertex));
    result->setProperty("currentCube", indexOf(mesh->getCubes(), owner.state.currentCube));
    result->setProperty("intercept", owner.state.currentIcpt);
    result->setProperty("pointer", point(owner.state.currentMouse));
    result->setProperty("selected", selected);
    result->setProperty("frames", int(owner.getSelectedMovingVerts().size()));
    result->setProperty("authoredPointCommands", authoredPoints);
    result->setProperty("railPointCommands", railPoints);
    result->setProperty("strokeCommands", strokes);
    return juce::var(result.get());
}

std::pair<Vertex2, Vertex2> endpoints(Interactor& owner) {
    if (auto* surface = dynamic_cast<Interactor3D*>(&owner)) {
        const auto& pairs = surface->getInterceptPairs();
        REQUIRE(pairs.size() > 2);
        return { Vertex2(pairs.front()), Vertex2(pairs.back()) };
    }
    const auto snapshot = owner.rasterizerSnapshot();
    std::vector<Vertex2> candidates;
    for (const auto& intercept : snapshot.intercepts()) {
        if (intercept.x >= 0.f && intercept.x <= 1.f && intercept.y >= 0.f && intercept.y <= 1.f) {
            candidates.emplace_back(intercept.x, intercept.y);
        }
    }
    REQUIRE(candidates.size() >= 2);
    return { candidates.front(), candidates.back() };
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

TEST_CASE("Original vertex-hover menu keeps global XOR tick and real Delay history independent",
          "[cycle][original-vertex-hover][menu][history]") {
    ColdBootstrapProof::PrivateHome home;
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& settings = repo.get<Settings>("Settings");
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    repo.get<Updater>("Updater").setThrottling(false, 0);
    watch.reset();
    REQUIRE(settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 0);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalVertexHover.menu.v1");
    result->setProperty("default", menuFacts(repo));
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
    const auto copies = MeshOperationDiagnostics::counts();
    for (const int expected : { 1, 0 }) {
        toggle(repo);
        REQUIRE(settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == expected);
        REQUIRE_FALSE(watch.getHaveEdited());
        REQUIRE(watch.getUndoManager().getRedoDescription() == redo);
        result->setProperty(expected == 1 ? "enabled" : "disabled", menuFacts(repo));
    }
    invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    result->setProperty("delayRedone", menuFacts(repo));
    invoke(KeyboardInputHandler::CommandUndo);
    juce::TemporaryFile preferences;
    const juce::String encoded("<SettingsDocument><Settings ViewVertsOnlyOnHover=\"3\"/></SettingsDocument>");
    REQUIRE(preferences.getFile().replaceWithText(encoded));
    settings.createSettingsFile(preferences.getFile().getFullPathName());
    auto settingsDocument = juce::XmlDocument::parse(encoded);
    REQUIRE(settingsDocument != nullptr);
    juce::XmlElement plugin("Plugin");
    plugin.addChildElement(settingsDocument.release());
    settings.readGlobalSettings(&plugin);
    REQUIRE(settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 3);
    result->setProperty("loadedRaw3", menuFacts(repo));
    for (const int expected : { 2, 3 }) {
        toggle(repo);
        REQUIRE(settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == expected);
        REQUIRE_FALSE(watch.getHaveEdited());
        result->setProperty("rawXor" + juce::String(expected), menuFacts(repo));
    }
    // Field-codec control only: the full Cycle registry includes unnamed runtime
    // globals, whose existing writer produces malformed XML (tracked separately).
    Settings fieldCodec(nullptr);
    fieldCodec.initialiseSettings();
    fieldCodec.createSettingsFile(preferences.getFile().getFullPathName());
    fieldCodec.readGlobalSettings(&plugin);
    REQUIRE(fieldCodec.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 3);
    fieldCodec.saveGlobalSettings(&plugin);
    Settings restored(nullptr);
    restored.initialiseSettings();
    restored.createSettingsFile(preferences.getFile().getFullPathName());
    restored.readGlobalSettings(&plugin);
    REQUIRE(restored.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 3);
    result->setProperty("registeredFieldCodecRoundtrip", restored.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover));
    const auto documentSettings = settings.writeJSON();
    REQUIRE(documentSettings.getDynamicObject() != nullptr);
    REQUIRE_FALSE(documentSettings.getDynamicObject()->hasProperty("ViewVertsOnlyOnHover"));
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    receipt("vertex-hover-menu-v1.json", juce::var(result.get()));
}

TEST_CASE("Original hover-only render gates retain every 2D rail and suppress opposite hover linking",
          "[cycle][original-vertex-hover][paint][link]") {
    ColdBootstrapProof::PrivateHome home;
    OverlayPasses overlayPasses;
    for (const auto domain : { Domain::Time, Domain::Magnitude, Domain::Phase }) {
        Fixture fixture("Cello", domain, Vertex::Time);
        std::vector<std::pair<const char*, Interactor*>> owners {
            { "curve", &fixture.opposite() }, { "surface", &fixture.input }
        };
        if (domain == Domain::Time) {
            auto& guide = fixture.repo.get<GuideCurvePanel>("GuideCurvePanel");
            guide.Panel::getComponent()->setSize(600, 260);
            fixture.library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
            guide.layerChanged();
            guide.rasterizeAllTables();
            owners.emplace_back("guide", &guide);
            auto& envelope = fixture.repo.get<EnvelopeInter2D>("EnvelopeInter2D");
            fixture.repo.get<Envelope2D>("Envelope2D").Panel::getComponent()->setSize(600, 260);
            envelope.switchedEnvelope(LayerGroups::GroupVolume, true, true);
            envelope.performUpdate(Update);
            owners.emplace_back("envelope", &envelope);
        }
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("schema", "OriginalVertexHover.paint.v1");
        for (const auto& [name, source] : owners) {
            auto& owner = *source;
            const auto [first, second] = endpoints(owner);
            owner.mouseEnter(fixture.pointer(owner, first, 0));
            owner.mouseMove(fixture.pointer(owner, first, 0));
            owner.mouseDown(fixture.pointer(owner, first, juce::ModifierKeys::leftButtonModifier));
            owner.mouseUp(fixture.pointer(owner, first, 0));
            fixture.settle();
            owner.mouseExit(fixture.pointer(owner, first, 0));
            const auto selected = owner.getSelected();
            const auto snapshot = owner.rasterizerSnapshot();
            const auto current = owner.state.currentVertex;
            const auto beforeWork = updateWork(fixture);
            const auto tables = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
            juce::DynamicObject::Ptr phases = new juce::DynamicObject();
            phases->setProperty("alwaysOutside", paintFacts(fixture, owner));
            toggle(fixture.repo);
            REQUIRE(owner.state.currentVertex == current);
            REQUIRE(owner.getSelected() == selected);
            const auto outside = paintFacts(fixture, owner);
            REQUIRE(int(outside["authoredPointCommands"]) == 0);
            if (owner.is3DInteractor()) {
                REQUIRE(int(outside["strokeCommands"]) == 0);
            } else if (!snapshot.colorPoints().empty()) {
                REQUIRE(int(outside["railPointCommands"]) > 0);
            }
            phases->setProperty("hoverOnlyOutside", outside);
            owner.mouseEnter(fixture.pointer(owner, second, 0));
            phases->setProperty("entered", paintFacts(fixture, owner));
            owner.mouseMove(fixture.pointer(owner, second, 0));
            const auto inside = paintFacts(fixture, owner);
            REQUIRE(int(inside["authoredPointCommands"]) > 0);
            phases->setProperty("moved", inside);
            const auto retained = owner.state.currentVertex;
            owner.mouseExit(fixture.pointer(owner, second, 0));
            REQUIRE(owner.state.currentVertex == retained);
            REQUIRE(owner.getSelected() == selected);
            phases->setProperty("left", paintFacts(fixture, owner));
            toggle(fixture.repo);
            phases->setProperty("disabledOutside", paintFacts(fixture, owner));
            const auto retainedSnapshot = owner.rasterizerSnapshot();
            REQUIRE(&retainedSnapshot.intercepts() == &snapshot.intercepts());
            REQUIRE(updateWork(fixture) == beforeWork);
            REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == tables);
            result->setProperty(name, juce::var(phases.get()));
        }
        const auto [first, second] = endpoints(fixture.input);
        fixture.input.mouseMove(fixture.pointer(fixture.input, first, 0));
        fixture.input.mouseMove(fixture.pointer(fixture.input, second, 0));
        REQUIRE(fixture.opposite().state.currentMouse.x == fixture.input.state.currentMouse.y);
        result->setProperty("linkedSurface", paintFacts(fixture, fixture.opposite()));
        const auto oppositePointer = fixture.opposite().state.currentMouse;
        const auto oppositeVertex = fixture.opposite().state.currentVertex;
        toggle(fixture.repo);
        fixture.input.mouseMove(fixture.pointer(fixture.input, first, 0));
        REQUIRE(fixture.opposite().state.currentMouse == oppositePointer);
        REQUIRE(fixture.opposite().state.currentVertex == oppositeVertex);
        result->setProperty("linkSuppressed", paintFacts(fixture, fixture.opposite()));
        toggle(fixture.repo);
        REQUIRE(fixture.opposite().state.currentMouse == oppositePointer);
        fixture.input.mouseMove(fixture.pointer(fixture.input, second, 0));
        REQUIRE(fixture.opposite().state.currentMouse.x == fixture.input.state.currentMouse.y);
        result->setProperty("linkRestoredByRealMove", paintFacts(fixture, fixture.opposite()));
        receipt("vertex-hover-paint-domain" + juce::String(int(domain)) + "-v1.json", juce::var(result.get()));
    }
}
