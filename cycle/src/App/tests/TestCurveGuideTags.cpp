#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/SourceMeshChooserSession.h>
#include <App/TimeGraphicSource.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/UndoableActions.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceFixture.h"
#include "../CycleTour.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"

namespace {

using Recorder = OriginalSurfaceAuthoring::Recorder;
using Command = SurfaceAuthoringTrace::Command;
using Domain = OriginalSurfaceAuthoring::Domain;

void receipt(const char* name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto size = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_CURVE_GUIDE_TAGS_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == size);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), size) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_CURVE_GUIDE_TAGS_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), size));
    }
    std::cout << "OriginalCurveGuideTags " << name << " bytes=" << size << '\n';
}

struct Passes {
    Passes() :
            previous (juce::SystemStats::getEnvironmentVariable("CYCLE_PANEL_ABLATE", {}))
        ,   present  (std::getenv("CYCLE_PANEL_ABLATE") != nullptr) {
        set("all");
    }
    ~Passes() { set(present ? previous.toRawUTF8() : nullptr); }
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

struct PanelAccess : Panel {
    static auto metrics() { return &PanelAccess::guideCurveTags; }
};

juce::var rectangle(const juce::Rectangle<float>& value) {
    return juce::Array<juce::var> { value.getX(), value.getY(), value.getWidth(), value.getHeight() };
}

struct Capture {
    juce::var facts;
    std::vector<Command> tags;
    int multipleDimensions {};
    int foreignCubes {};
    bool outsideHorizontal {};
};

struct Fixture {
    Fixture(const char* preset, Domain domain) :
            source   (preset, domain, Vertex::Time)
        ,   input    (source.opposite())
        ,   panel    (dynamic_cast<Panel2D&>(*input.panel))
        ,   previous (panel.getPanelRenderer())
        ,   resources(panel, recorder) {
        panel.setPanelRenderer(&recorder);
    }
    ~Fixture() { panel.setPanelRenderer(previous); }

    Capture capture(bool renderGate = false) {
        const juce::ScopedLock audio(source.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
        const juce::ScopedLock calculation(source.repo.get<VisualDsp>("VisualDsp").getCalculationLock());
        const GuideCurveProvider::ScopedAccess access(source.repo.getGuideCurveProviderPtr());
        recorder.commands.clear();
        // Pending text preparation is genuine Panel work. With all passes
        // ablated it creates the same atlas without entering toolkit GL paint.
        panel.render();
        if (!renderGate) {
            recorder.commands.clear();
            panel.drawGuideCurveTags();
        }
        Capture result;
        juce::Array<juce::var> commands;
        for (const auto& command : recorder.commands) {
            if (command.kind == SurfaceAuthoringTrace::Kind::Texture && command.textureRole == 5) {
                result.tags.push_back(command);
                juce::DynamicObject::Ptr tag = new juce::DynamicObject();
                tag->setProperty("source", rectangle(command.source));
                tag->setProperty("bounds", rectangle(command.target));
                tag->setProperty("colour", juce::Array<juce::var> {
                    command.first.v[0], command.first.v[1], command.first.v[2], command.first.v[3]
                });
                commands.add(juce::var(tag.get()));
                result.outsideHorizontal |= command.target.getX() < 0.f || command.target.getRight() > panel.getWidth();
            }
        }
        const auto snapshot = input.rasterizerSnapshot();
        const auto admission = input.meshElementAdmission(snapshot);
        auto* mesh = source.library.getEffectiveMesh(input.layerType);
        REQUIRE(mesh != nullptr);
        juce::Array<juce::var> curves;
        for (const auto& curve : snapshot.curves()) {
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("b", juce::Array<juce::var> { curve.b.x, curve.b.y });
            row->setProperty("d", juce::Array<juce::var> { curve.tp.d.x, curve.tp.d.y });
            auto* cube = curve.b.cube;
            const auto found = std::find(mesh->getCubes().begin(), mesh->getCubes().end(), cube);
            const int ordinal = found == mesh->getCubes().end() ? -1 : int(found - mesh->getCubes().begin());
            const bool foreign = cube != nullptr && ordinal < 0;
            const bool admitted = cube != nullptr && (!admission.cube || admission.cube(cube));
            row->setProperty("cube", ordinal);
            row->setProperty("hasCube", cube != nullptr);
            row->setProperty("foreign", foreign);
            row->setProperty("admitted", admitted);
            result.foreignCubes += foreign;
            juce::Array<juce::var> channels;
            int validChannels {};
            // C1 admission is a retired-element denial set, not positive mesh
            // membership. Annotate foreign facts without dereferencing them;
            // the authoritative draw above remains completely unchanged.
            if (ordinal >= 0 && admitted) {
                row->setProperty("deformed", cube->isDeformed());
                for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                    const int channel = cube->guideCurveAt(dimension);
                    channels.add(channel);
                    validChannels += juce::isPositiveAndBelow(channel, 32);
                }
            }
            result.multipleDimensions += validChannels > 1;
            row->setProperty("channels", channels);
            curves.add(juce::var(row.get()));
        }
        juce::Array<juce::var> metrics;
        for (const auto& metric : panel.*PanelAccess::metrics()) {
            metrics.add(rectangle(metric));
        }
        REQUIRE(metrics.size() == 32);
        const auto bounds = panel.getViewportBounds();
        const auto zoom = panel.getZoomPanel()->rect;
        juce::DynamicObject::Ptr facts = new juce::DynamicObject();
        facts->setProperty("schema", "OriginalCurveGuideTags.v1");
        facts->setProperty("source", input.getName());
        facts->setProperty("group", input.layerType);
        facts->setProperty("renderGate", renderGate);
        facts->setProperty("bounds", juce::Array<juce::var> {
            bounds.width, bounds.height, bounds.paddingLeft, bounds.paddingRight, bounds.verticalPadding
        });
        facts->setProperty("panelHeight", panel.getHeight());
        facts->setProperty("zoom", juce::Array<juce::var> { zoom.x, zoom.y, zoom.w, zoom.h });
        facts->setProperty("pointSizeScale", source.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::PointSizeScale));
        facts->setProperty("rawScales", source.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::DrawScales));
        facts->setProperty("mouseOver", input.state.mouseFlags[PanelState::MouseOver]);
        facts->setProperty("metrics", metrics);
        facts->setProperty("curves", curves);
        facts->setProperty("tags", commands);
        facts->setProperty("foreignRawCubes", result.foreignCubes);
        result.facts = juce::var(facts.get());
        return result;
    }

    void chooseSize(int id) {
        source.repo.get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(id, SynthMenuBarModel::ViewMenu);
    }

    Recorder recorder;
    OriginalSurfaceAuthoring::Fixture source;
    Interactor& input;
    Panel2D& panel;
    PanelRenderer* previous;
    OriginalSurfaceAuthoring::Resources resources;
};

void requireTags(const Capture& first, const Capture& second) {
    REQUIRE(first.tags.size() == second.tags.size());
    for (std::size_t index = 0; index < first.tags.size(); ++index) {
        REQUIRE(first.tags[index].source == second.tags[index].source);
        REQUIRE(first.tags[index].target == second.tags[index].target);
        REQUIRE(first.tags[index].first == second.tags[index].first);
    }
}

}

TEST_CASE("Original prepared Time and Phase curve Guide tags retain literal atlas anchors colors order and navigation",
          "[cycle][original-curve-guide-tags][projection]") {
    ColdBootstrapProof::PrivateHome home;
    Passes passes;
    juce::Array<juce::var> panels;
    struct Context {
        const char* preset;
        Domain domain;
        bool empty;
    };
    for (const auto& context : { Context { "Cello", Domain::Time, false },
                                Context { "Cello", Domain::Phase, false },
                                Context { "SatBass2", Domain::Phase, true } }) {
        const auto domain = context.domain;
        Fixture fixture(context.preset, domain);
        fixture.chooseSize(16);
        const auto raw = fixture.input.rasterizerSnapshot();
        const auto guidePreparations = fixture.source.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
        juce::DynamicObject::Ptr phases = new juce::DynamicObject();
        phases->setProperty("preset", context.preset);
        const auto small = fixture.capture();
        REQUIRE(int(small.facts["pointSizeScale"]) == 1);
        int admitted {};
        int deformed {};
        int validChannels {};
        const auto* curves = small.facts["curves"].getArray();
        REQUIRE(curves != nullptr);
        for (const auto& curve : *curves) {
            admitted += bool(curve["admitted"]);
            deformed += bool(curve["deformed"]);
            if (const auto* channels = curve["channels"].getArray()) {
                for (const auto& channel : *channels) {
                    validChannels += juce::isPositiveAndBelow(int(channel), 32);
                }
            }
        }
        std::cout << "OriginalCurveGuideTags domain=" << int(domain) << " curves=" << curves->size()
                  << " admitted=" << admitted << " deformed=" << deformed << " channels=" << validChannels
                  << " tags=" << small.tags.size() << " foreign=" << small.foreignCubes << '\n';
        if (context.empty) {
            auto* mesh = fixture.source.library.getEffectiveMesh(fixture.input.layerType);
            REQUIRE(mesh != nullptr);
            REQUIRE(mesh->getCubes().empty());
            REQUIRE(raw.curves().empty());
            REQUIRE(small.tags.empty());
            phases->setProperty("emptySource", small.facts);
            panels.add(juce::var(phases.get()));
            continue;
        }
        REQUIRE_FALSE(small.tags.empty());
        phases->setProperty("size1", small.facts);
        fixture.chooseSize(17);
        const auto large = fixture.capture();
        REQUIRE(int(large.facts["pointSizeScale"]) == 2);
        REQUIRE_FALSE(large.tags.empty());
        REQUIRE(large.tags.size() == small.tags.size());
        phases->setProperty("size2", large.facts);
        auto& zoom = *fixture.panel.getZoomPanel();
        const auto before = zoom.rect;
        zoom.zoomIn(false, 450, 130, 2.f);
        REQUIRE(zoom.rect != before);
        phases->setProperty("navigate1", fixture.capture().facts);
        const auto previous = zoom.rect;
        zoom.zoomIn(false, 400, 130, 1.6f);
        REQUIRE(zoom.rect != previous);
        const auto navigated = fixture.capture();
        if (domain == Domain::Time) {
            REQUIRE(navigated.outsideHorizontal);
        }
        phases->setProperty("navigate2", navigated.facts);
        const auto after = fixture.input.rasterizerSnapshot();
        REQUIRE(&after.curves() == &raw.curves());
        REQUIRE(fixture.source.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guidePreparations);
        if (domain == Domain::Time) {
            // Time's base drawScales is empty: this invokes the real render gate
            // without introducing another CommonGfx caption recorder.
            Passes::set("background,baked-textures,pre-draw,curves,outline,post-curve,post-verts,final-selection,pencil,selection-rect");
            const Vertex2 point(raw.curves().front().b.x, raw.curves().front().b.y);
            fixture.input.mouseEnter(fixture.source.pointer(fixture.input, point, 0));
            const auto hovered = fixture.capture(true);
            requireTags(hovered, navigated);
            phases->setProperty("hovered", hovered.facts);
            fixture.chooseSize(8);
            const auto hidden = fixture.capture(true);
            REQUIRE(hidden.tags.empty());
            phases->setProperty("scalesOff", hidden.facts);
            fixture.chooseSize(8);
            fixture.input.mouseExit(fixture.source.pointer(fixture.input, point, 0));
            const auto outside = fixture.capture(true);
            REQUIRE(outside.tags.empty());
            phases->setProperty("outside", outside.facts);
            Passes::set("all");
        }
        panels.add(juce::var(phases.get()));
    }
    receipt("curve-guide-tags-projection-v1.json", panels);
}

TEST_CASE("Original Inspector Guide assignment and typed source chooser preview restore the displayed curve tags",
          "[cycle][original-curve-guide-tags][mapping][preview]") {
    ColdBootstrapProof::PrivateHome home;
    Passes passes;
    Fixture fixture("Cello", Domain::Time);
    auto& repo = fixture.source.repo;
    const auto initial = fixture.capture();
    REQUIRE_FALSE(initial.tags.empty());
    const auto raw = fixture.input.rasterizerSnapshot();
    const auto admission = fixture.input.meshElementAdmission(raw);
    auto* mesh = fixture.input.getMesh();
    REQUIRE(mesh != nullptr);
    VertCube* target {};
    for (const auto& curve : raw.curves()) {
        const auto found = std::find(mesh->getCubes().begin(), mesh->getCubes().end(), curve.b.cube);
        if (found != mesh->getCubes().end() && (!admission.cube || admission.cube(*found)) && (*found)->isDeformed()) {
            target = *found;
            break;
        }
    }
    REQUIRE(target != nullptr);
    fixture.input.getSelected() = { target->getVertex(0) };
    fixture.input.setMovingVertsFromSelected();
    auto& inspector = repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
    inspector.setSize(219, 211);
    inspector.updateComboBoxes();
    inspector.focusGained(&fixture.input);
    auto* box = dynamic_cast<juce::ComboBox*>(inspector.getComponent(CycleTour::TargAmpBox));
    REQUIRE(box != nullptr);
    REQUIRE(box->isEnabled());
    const int phaseChannel = target->guideCurveAt(Vertex::Phase);
    REQUIRE(juce::isPositiveAndBelow(phaseChannel, 32));
    const int original = target->guideCurveAt(Vertex::Amp);
    REQUIRE(original == -1);
    const int channel = 0;
    REQUIRE(fixture.source.library.getLayerGroup(LayerGroups::GroupGuideCurve).size() > channel);
    repo.get<EditWatcher>("EditWatcher").reset();
    box->setSelectedId(channel + 2, juce::sendNotificationSync);
    juce::Array<const juce::UndoableAction*> actions;
    repo.get<EditWatcher>("EditWatcher").getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    auto* action = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst()));
    REQUIRE(action != nullptr);
    const auto drain = [&] {
        action->handleUpdateNowIfNeeded();
        inspector.cancelPendingUpdate();
        fixture.source.settle();
    };
    drain();
    // Frozen C1 Guide assignment records the initial choice without applying it
    // (ui-bugs: first mutation skipped). Its actual redo performs the first write.
    REQUIRE(target->guideCurveAt(Vertex::Amp) == original);
    const auto skipped = fixture.capture();
    requireTags(skipped, initial);
    auto& watch = repo.get<EditWatcher>("EditWatcher");
    watch.undo();
    drain();
    REQUIRE(target->guideCurveAt(Vertex::Amp) == original);
    watch.redo();
    drain();
    REQUIRE(target->guideCurveAt(Vertex::Amp) == channel);
    REQUIRE(target->guideCurveAt(Vertex::Phase) == phaseChannel);
    const auto assigned = fixture.capture();
    REQUIRE(assigned.multipleDimensions > 0);
    juce::DynamicObject::Ptr phases = new juce::DynamicObject();
    phases->setProperty("initial", initial.facts);
    phases->setProperty("initialChoiceSkipped", skipped.facts);
    phases->setProperty("assigned", assigned.facts);
    MeshPresetCatalog<Mesh> catalog("mesh");
    catalog.appendDirectory(juce::File(CYCLE_SOURCE_DIR).getChildFile("content/mesh/waveform"));
    REQUIRE_FALSE(catalog.entries().empty());
    auto* preview = catalog.preview(catalog.entries().front().id);
    REQUIRE(preview != nullptr);
    SourceMeshChooserSession chooser(repo);
    const auto binding = fixture.source.library.currentLayerTarget(LayerGroups::GroupTime);
    const auto token = chooser.open(binding);
    REQUIRE(token != 0);
    REQUIRE(chooser.preview(token, preview));
    REQUIRE(TimeGraphicSource(repo).isPreparedBinding(binding, preview));
    REQUIRE(fixture.source.library.getEffectiveMesh(LayerGroups::GroupTime) == preview);
    phases->setProperty("preview", fixture.capture().facts);
    const auto ticket = chooser.leave(token);
    REQUIRE(chooser.revert(ticket));
    REQUIRE(TimeGraphicSource(repo).isPreparedBinding(binding, mesh));
    REQUIRE(fixture.source.library.getEffectiveMesh(LayerGroups::GroupTime) == mesh);
    const auto restored = fixture.capture();
    requireTags(restored, assigned);
    phases->setProperty("restored", restored.facts);
    REQUIRE(chooser.cancel(token));
    receipt("curve-guide-tags-mapping-preview-v1.json", juce::var(phases.get()));
}
