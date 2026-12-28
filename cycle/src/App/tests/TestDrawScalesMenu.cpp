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
#include <App/SingletonAccessor.h>
#include <App/VertexSizeListener.h>
#include <UI/Panels/CommonGL.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceFixture.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../UI/VertexPanels/Envelope2D.h"

namespace {

using Fixture = OriginalSurfaceAuthoring::Fixture;
using Recorder = OriginalSurfaceAuthoring::Recorder;
using Command = SurfaceAuthoringTrace::Command;
using Kind = SurfaceAuthoringTrace::Kind;

void receipt(const juce::var& facts) {
    constexpr const char* name = "draw-scales-menu-v1.json";
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_DRAW_SCALES_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_DRAW_SCALES_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalDrawScales " << name << " bytes=" << bytes << '\n';
}

// Existing diagnostic ablation removes unrelated GL passes, retaining the real
// Panel::render scales branch, authored points/intercepts and ordinary depth rails.
struct OverlayPasses {
    OverlayPasses() :
            previous (juce::SystemStats::getEnvironmentVariable("CYCLE_PANEL_ABLATE", {}))
        ,   present  (std::getenv("CYCLE_PANEL_ABLATE") != nullptr) {
        set("background,baked-textures,pre-draw,curves,outline,post-curve,post-verts,final-selection,pencil,selection-rect");
    }
    ~OverlayPasses() { set(present ? previous.toRawUTF8() : nullptr); }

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

struct Observer final :
        SingletonAccessor
    ,   VertexSizeListener
    ,   juce::ChangeListener {
    Observer() : SingletonAccessor(nullptr, "OriginalDrawScalesObserver") {}
    void vertexSizeChanged() override { ++resizes; }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { ++updates; }
    std::uint64_t resizes {};
    std::uint64_t updates {};
};

// Some original drawScales implementations submit through CommonGfx directly.
// Record only that toolkit leaf; original captions, placement and visibility run.
struct CaptionRecorder final : CommonGL {
    CaptionRecorder(Panel& panel, Recorder& recorder) : CommonGL(&panel), recorder(recorder) {}
    void drawSubTexture(Texture* texture, const juce::Rectangle<float>& source) override {
        recorder.drawCachedTexture(texture, source);
    }
    void setCurrentColour(const Color& colour) override { recorder.setCurrentColour(colour); }
    void checkErrors() override {}
    Recorder& recorder;
};

struct PanelAccess : Panel {
    static auto graphics() { return &PanelAccess::gfx; }
};

struct PaintTarget {
    explicit PaintTarget(Panel& panel) :
            panel            (panel)
        ,   previousRenderer (panel.getPanelRenderer())
        ,   previousGraphics (std::move(panel.*PanelAccess::graphics()))
        ,   resources        (panel, recorder) {
        panel.setGraphicsHelper(new CaptionRecorder(panel, recorder));
        panel.setPanelRenderer(&recorder);
    }
    ~PaintTarget() {
        panel.setPanelRenderer(previousRenderer);
        panel.setGraphicsHelper(previousGraphics.release());
    }
    Recorder recorder;
    Panel& panel;
    PanelRenderer* previousRenderer;
    std::unique_ptr<CommonGfx> previousGraphics;
    OriginalSurfaceAuthoring::Resources resources;
};

juce::var menuFacts(SingletonRepo& repo) {
    const auto menu = repo.get<SynthMenuBarModel>("SynthMenuBarModel").getMenuForIndex(SynthMenuBarModel::ViewMenu, "View");
    juce::PopupMenu::MenuItemIterator iterator(menu, false);
    REQUIRE(iterator.next());
    REQUIRE(iterator.getItem().text == "Waveform waterfall");
    REQUIRE(iterator.next());
    const auto& item = iterator.getItem();
    const int raw = repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawScales);
    REQUIRE(item.itemID == 8);
    REQUIRE(item.text == "Draw scales and tags");
    REQUIRE(item.isEnabled);
    REQUIRE_FALSE(item.isSeparator);
    REQUIRE(item.subMenu == nullptr);
    REQUIRE(item.commandManager == nullptr);
    REQUIRE(item.shortcutKeyDescription.isEmpty());
    REQUIRE(item.isTicked == (raw == 1));
    REQUIRE(iterator.next());
    REQUIRE(iterator.getItem().text == "Draw verts only on hover");
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("id", item.itemID);
    result->setProperty("label", item.text);
    result->setProperty("raw", raw);
    result->setProperty("checked", item.isTicked);
    result->setProperty("enabled", item.isEnabled);
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    result->setProperty("dirty", watch.getHaveEdited());
    result->setProperty("undo", watch.getUndoManager().getUndoDescription());
    result->setProperty("redo", watch.getUndoManager().getRedoDescription());
    return juce::var(result.get());
}

struct Paint {
    std::vector<Command> geometry;
    std::array<int, 6> textures {};
    juce::var facts;
};

Paint paint(Fixture& fixture, PaintTarget& target, bool textVisible) {
    target.recorder.commands.clear();
    {
        const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
        const juce::ScopedLock calculation(fixture.repo.get<VisualDsp>("VisualDsp").getCalculationLock());
        const GuideCurveProvider::ScopedAccess access(fixture.repo.getGuideCurveProviderPtr());
        target.panel.render();
    }
    Paint result;
    int pointPasses {};
    int railEndpoints {};
    juce::Array<juce::var> textures;
    for (const auto& command : target.recorder.commands) {
        if (command.kind == Kind::Points || command.kind == Kind::Line
                || command.kind == Kind::Gradient || command.kind == Kind::Strip) {
            result.geometry.push_back(command);
            pointPasses += command.kind == Kind::Points;
            railEndpoints += command.kind == Kind::Points && !command.scale;
        } else if (command.kind == Kind::Texture) {
            REQUIRE(juce::isPositiveAndBelow(command.textureRole, int(result.textures.size())));
            ++result.textures[std::size_t(command.textureRole)];
            textures.add(juce::Array<juce::var> { command.textureRole,
                command.target.getX(), command.target.getY(), command.target.getWidth(), command.target.getHeight(),
                command.source.getX(), command.source.getY(), command.source.getWidth(), command.source.getHeight() });
        }
    }
    REQUIRE_FALSE(result.geometry.empty());
    REQUIRE(pointPasses > 0);
    if (dynamic_cast<Envelope2D*>(&target.panel) != nullptr) {
        REQUIRE(railEndpoints > 0);
    }
    REQUIRE((result.textures[2] + result.textures[3] > 0) == textVisible);
    REQUIRE((result.textures[4] > 0) == (textVisible && dynamic_cast<Envelope2D*>(&target.panel) != nullptr));
    if (!textVisible) {
        REQUIRE(result.textures[5] == 0);
    } else if (&target.panel == &fixture.surface) {
        REQUIRE(result.textures[5] > 0);
    }
    juce::DynamicObject::Ptr facts = new juce::DynamicObject();
    facts->setProperty("texturesRoleTargetSource", textures);
    facts->setProperty("geometryCommands", int(result.geometry.size()));
    facts->setProperty("pointPasses", pointPasses);
    facts->setProperty("railEndpointPasses", railEndpoints);
    result.facts = juce::var(facts.get());
    return result;
}

void requireGeometry(const Paint& actual, const Paint& expected) {
    REQUIRE(actual.geometry.size() == expected.geometry.size());
    for (std::size_t index = 0; index < actual.geometry.size(); ++index) {
        const auto& first = actual.geometry[index];
        const auto& second = expected.geometry[index];
        REQUIRE(first.kind == second.kind);
        REQUIRE(first.scale == second.scale);
        REQUIRE(first.pointSize == second.pointSize);
        REQUIRE(first.first == second.first);
        REQUIRE(first.last == second.last);
        REQUIRE(first.positions == second.positions);
    }
}

std::array<std::uint64_t, 3> work(const Fixture& fixture) {
    std::array<std::uint64_t, 3> result {};
    for (const auto& source : fixture.work) {
        result[0] += source.updates;
        result[1] += source.reductions;
        result[2] += source.restores;
    }
    return result;
}

}

TEST_CASE("Original Draw scales and tags preserves raw XOR ticks history quiet work and independent hover paint gates",
          "[cycle][original-draw-scales][menu][paint][history]") {
    ColdBootstrapProof::PrivateHome home;
    REQUIRE(MeshOperationDiagnostics::enabled());
    OverlayPasses passes;
    Observer observer;
    Fixture fixture("Cello", OriginalSurfaceAuthoring::Domain::Time, Vertex::Time);
    auto& repo = fixture.repo;
    auto& updater = repo.get<Updater>("Updater");
    repo.addExternal(&observer);
    updater.addChangeListener(&observer);
    auto& envelope = repo.get<EnvelopeInter2D>("EnvelopeInter2D");
    auto& envelopePanel = repo.get<Envelope2D>("Envelope2D");
    envelopePanel.Panel::getComponent()->setSize(600, 260);
    envelope.switchedEnvelope(LayerGroups::GroupVolume, true, true);
    envelope.performUpdate(Update);
    PaintTarget surface(fixture.surface);
    PaintTarget env(envelopePanel);
    REQUIRE_FALSE(fixture.input.getInterceptPairs().empty());
    const Vertex2 surfacePoint(fixture.input.getInterceptPairs().front());
    const auto envSnapshot = envelope.rasterizerSnapshot();
    REQUIRE_FALSE(envSnapshot.intercepts().empty());
    const Vertex2 envelopePoint(envSnapshot.intercepts().front().x, envSnapshot.intercepts().front().y);
    const auto hover = [&](bool inside) {
        if (inside) {
            fixture.input.mouseEnter(fixture.pointer(fixture.input, surfacePoint, 0));
            fixture.input.mouseMove(fixture.pointer(fixture.input, surfacePoint, 0));
            envelope.mouseEnter(fixture.pointer(envelope, envelopePoint, 0));
            envelope.mouseMove(fixture.pointer(envelope, envelopePoint, 0));
        } else {
            fixture.input.mouseExit(fixture.pointer(fixture.input, surfacePoint, 0));
            envelope.mouseExit(fixture.pointer(envelope, envelopePoint, 0));
        }
        fixture.settle();
        envelope.AsyncUIUpdater::handleUpdateNowIfNeeded();
    };
    hover(true);
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    auto& group = repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double original = knob->getValue();
    group.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    group.sliderDragEnded(knob);
    const auto invoke = [&](int command) {
        REQUIRE(repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager().invoke(
                juce::ApplicationCommandTarget::InvocationInfo(command), false));
    };
    invoke(KeyboardInputHandler::CommandUndo);
    fixture.settle();
    envelope.AsyncUIUpdater::handleUpdateNowIfNeeded();
    REQUIRE(knob->getValue() == original);
    REQUIRE_FALSE(watch.getHaveEdited());
    REQUIRE(watch.getUndoManager().canRedo());
    const auto redo = watch.getUndoManager().getRedoDescription();
    const auto surfacePaint = paint(fixture, surface, true);
    const auto envPaint = paint(fixture, env, true);
    const auto numericWork = work(fixture);
    const auto raw = fixture.input.rasterizerSnapshot();
    const auto guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalDrawScales.v1");
    result->setProperty("scope", "Actual CPU toolkit submissions; no GL upload or font antialiasing claim");
    juce::Array<juce::var> phases;
    const auto capture = [&](bool visible, bool sameHover = true) {
        juce::DynamicObject::Ptr phase = new juce::DynamicObject();
        phase->setProperty("menu", menuFacts(repo));
        auto surfaceNow = paint(fixture, surface, visible);
        auto envelopeNow = paint(fixture, env, visible);
        if (sameHover) {
            requireGeometry(surfaceNow, surfacePaint);
            requireGeometry(envelopeNow, envPaint);
        }
        phase->setProperty("surface", surfaceNow.facts);
        phase->setProperty("envelope", envelopeNow.facts);
        phases.add(juce::var(phase.get()));
    };
    const auto toggle = [&] {
        updater.dispatchPendingMessages();
        const auto calls = observer.updates;
        const auto resizes = observer.resizes;
        const auto copies = MeshOperationDiagnostics::counts();
        const auto pending = std::array<std::uint32_t, 2> {
            surface.panel.getDirtyState().mask(), env.panel.getDirtyState().mask()
        };
        repo.get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(8, SynthMenuBarModel::ViewMenu);
        updater.dispatchPendingMessages();
        REQUIRE(observer.updates == calls);
        REQUIRE(observer.resizes == resizes);
        REQUIRE(surface.panel.getDirtyState().mask() == pending[0]);
        REQUIRE(env.panel.getDirtyState().mask() == pending[1]);
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
        REQUIRE(after.vertexCopies == copies.vertexCopies);
        REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == copies.jsonWrites);
        REQUIRE(after.xmlWrites == copies.xmlWrites);
        REQUIRE_FALSE(watch.getHaveEdited());
        REQUIRE(watch.getUndoManager().getRedoDescription() == redo);
    };
    capture(true);
    for (const int expected : { 0, 1 }) {
        toggle();
        REQUIRE(repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawScales) == expected);
        capture(expected != 0);
    }
    const auto surfaceCurrent = fixture.input.state.currentVertex;
    const auto envelopeCurrent = envelope.state.currentVertex;
    const auto surfaceSelected = fixture.input.getSelected();
    const auto envelopeSelected = envelope.getSelected();
    hover(false);
    capture(false, false);
    REQUIRE(fixture.input.state.currentVertex == surfaceCurrent);
    REQUIRE(envelope.state.currentVertex == envelopeCurrent);
    REQUIRE(fixture.input.getSelected() == surfaceSelected);
    REQUIRE(envelope.getSelected() == envelopeSelected);
    hover(true);
    juce::TemporaryFile preferences;
    const juce::String xml("<SettingsDocument><Settings DrawScales=\"3\"/></SettingsDocument>");
    REQUIRE(preferences.getFile().replaceWithText(xml));
    auto document = juce::XmlDocument::parse(xml);
    REQUIRE(document != nullptr);
    juce::XmlElement plugin("Plugin");
    plugin.addChildElement(document.release());
    auto& settings = repo.get<Settings>("Settings");
    settings.createSettingsFile(preferences.getFile().getFullPathName());
    settings.readGlobalSettings(&plugin);
    REQUIRE(settings.getGlobalSettingValue(AppSettings::DrawScales) == 3);
    capture(true);
    for (const int expected : { 2, 3 }) {
        toggle();
        REQUIRE(settings.getGlobalSettingValue(AppSettings::DrawScales) == expected);
        capture(true);
    }
    REQUIRE(work(fixture) == numericWork);
    const auto after = fixture.input.rasterizerSnapshot();
    REQUIRE(&after.intercepts() == &raw.intercepts());
    REQUIRE(after.waveY().get() == raw.waveY().get());
    REQUIRE(repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    result->setProperty("phases", phases);
    invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(settings.getGlobalSettingValue(AppSettings::DrawScales) == 3);
    result->setProperty("delayRedone", menuFacts(repo));
    receipt(juce::var(result.get()));
}
