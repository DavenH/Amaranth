#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Inter/InteractorListener.h>

#include "OriginalSurfaceFixture.h"
#include "../../CycleTour.h"
#include "../../../Audio/OscillatorLayerState.h"
#include "../../../Audio/Voices/SynthesizerVoice.h"
#include "../../../UI/Panels/VertexPropertiesPanel.h"

namespace OriginalSurfaceInteractionTrace {
namespace {

using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;

// Only destination vocabulary varies; numeric facts and their field ordering
// remain the literal writer sealed by the original surface click gate.
struct Output {
    const char* originalEnvironment;
    const char* evidenceEnvironment;
    const char* extension;
    const char* label;
};

constexpr Output clickOutput {
    "CYCLE_SURFACE_CLICK_ORIGINAL_DIR", "CYCLE_SURFACE_CLICK_EVIDENCE_DIR", ".click.json", "SurfaceClickOriginal"
};

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct VoiceFlags {
    using Type = SynthFlag SynthesizerVoice::*;
    friend Type member(VoiceFlags);
};

template struct PrivateRead<VoiceFlags, &SynthesizerVoice::flags>;

using Field = std::pair<const char*, juce::var>;

juce::var object(std::initializer_list<Field> fields) {
    juce::DynamicObject::Ptr result = new juce::DynamicObject;
    for (const auto& field : fields) {
        result->setProperty(field.first, field.second);
    }
    return juce::var(result.get());
}

juce::var point(Vertex2 value) {
    return juce::Array<juce::var> { double(value.x), double(value.y) };
}

juce::var buffer(Buffer<float> source) {
    juce::Array<juce::var> result;
    for (int index = 0; index < source.size(); ++index) {
        result.add(double(source[index]));
    }
    return result;
}

juce::var vertexValues(const Vertex& vertex) {
    juce::Array<juce::var> values;
    for (const float value : vertex.values) {
        values.add(double(value));
    }
    return values;
}

std::vector<float> meshValues(Mesh& source) {
    std::vector<float> result;
    for (const auto* vertex : source.getVerts()) {
        result.insert(result.end(), vertex->values, vertex->values + Vertex::numElements);
    }
    return result;
}

std::vector<float> meshValues(Fixture& fixture) {
    return meshValues(fixture.mesh());
}

juce::var selected(const std::vector<Vertex*>& source, const Identities& ids) {
    juce::Array<juce::var> result;
    for (auto* vertex : source) {
        result.add(ids.vertex(vertex));
    }
    return result;
}

juce::var frames(const std::vector<VertexFrame>& source, const Identities& ids) {
    juce::Array<juce::var> result;
    for (const auto& frame : source) {
        result.add(object({ { "vertex", ids.vertex(frame.vert) }, { "origin", point(frame.origin) },
                { "lastValid", point(frame.lastValid) }, { "values", vertexValues(*frame.vert) } }));
    }
    return result;
}

juce::var interaction(Interactor& input, const Identities& ids) {
    juce::Array<juce::var> corners;
    for (const auto corner : input.selectionCorners) {
        corners.add(point(corner));
    }
    juce::Array<juce::var> pivots;
    for (const auto pivot : input.state.pivots) {
        pivots.add(point(pivot));
    }
    const auto box = input.finalSelection;
    return object({ { "vertex", ids.vertex(input.state.currentVertex) }, { "cube", ids.cube(input.state.currentCube) },
            { "intercept", input.state.currentIcpt }, { "free", input.state.currentFreeVert },
            { "action", int(input.state.actionState) }, { "highlightedCorner", input.state.values[PanelState::HighlitCorner] },
            { "mouseOver", bool(input.state.mouseFlags[PanelState::MouseOver]) },
            { "simpleRepaint", bool(input.state.flags[PanelState::SimpleRepaint]) },
            { "loweredDetail", bool(input.state.flags[PanelState::LoweredRes]) },
            { "currentMouse", point(input.state.currentMouse) }, { "lastMouse", point(input.state.lastMouse) },
            { "start", point(input.state.start) }, { "selected", selected(input.getSelected(), ids) },
            { "singleXY", frames(input.state.singleXY, ids) }, { "singleHorizontal", frames(input.state.singleHorz, ids) },
            { "singleAll", frames(input.state.singleAll, ids) }, { "selectedFrames", frames(input.state.selectedFrame, ids) },
            { "corners", corners }, { "pivots", pivots },
            { "box", juce::Array<juce::var> { box.getX(), box.getY(), box.getWidth(), box.getHeight() } } });
}

juce::var mesh(Mesh& source, const Identities& ids) {
    juce::Array<juce::var> vertices;
    for (const auto* vertex : source.getVerts()) {
        juce::Array<juce::var> owners;
        for (auto* owner : vertex->owners) {
            owners.add(ids.cube(owner));
        }
        vertices.add(object({ { "values", vertexValues(*vertex) }, { "owners", owners } }));
    }
    juce::Array<juce::var> cubes;
    for (const auto* cube : source.getCubes()) {
        juce::Array<juce::var> corners;
        for (auto* vertex : cube->lineVerts) {
            corners.add(ids.vertex(vertex));
        }
        juce::Array<juce::var> channels;
        for (const int channel : cube->guideCurveChans) {
            channels.add(channel);
        }
        cubes.add(object({ { "corners", corners }, { "guideChannels", channels } }));
    }
    return object({ { "vertices", vertices }, { "cubes", cubes } });
}

juce::var mesh(Fixture& fixture, const Identities& ids) {
    return mesh(fixture.mesh(), ids);
}

juce::var inspector(VertexPropertiesPanel& panel, Interactor& input, Interactor* opposite = nullptr) {
    const std::array<int, Vertex::numElements> targets { CycleTour::TargTimeSlider, CycleTour::TargPhsSlider,
            CycleTour::TargAmpSlider, CycleTour::TargKeySlider, CycleTour::TargMorphSlider, CycleTour::TargCrvSlider };
    juce::Array<juce::var> rows;
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        auto* slider = dynamic_cast<juce::Slider*>(panel.getComponent(targets[std::size_t(dimension)]));
        REQUIRE(slider != nullptr);
        rows.add(object({ { "dimension", dimension }, { "caption", input.vertexProps.dimensionNames[dimension] },
                { "applicable", input.vertexProps.sliderApplicable[dimension] },
                { "guideApplicable", input.vertexProps.guideCurveApplicable[dimension] },
                { "limitStart", double(input.vertexLimits[dimension].getStart()) },
                { "limitEnd", double(input.vertexLimits[dimension].getEnd()) },
                { "enabled", slider->isEnabled() }, { "value", slider->getValue() },
                { "minimum", slider->getMinimum() }, { "maximum", slider->getMaximum() } }));
    }
    const int focus = panel.getCurrentInteractor() == &input ? 1
            : opposite != nullptr && panel.getCurrentInteractor() == opposite ? 2 : 0;
    return object({ { "focused", panel.getCurrentInteractor() == &input }, { "focusOwner", focus }, { "rows", rows },
            { "isEnvelope", input.vertexProps.isEnvelope },
            { "ampVsPhaseApplicable", input.vertexProps.ampVsPhaseApplicable } });
}

juce::var inspector(Fixture& fixture) {
    return inspector(fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel"),
            fixture.input, &fixture.opposite());
}

juce::var audio(Fixture& fixture) {
    const auto available = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
    auto& synth = fixture.repo.get<SynthAudioSource>("SynthAudioSource").synth;
    juce::Array<juce::var> voices;
    for (int index = 0; index < synth.getNumVoices(); ++index) {
        const auto* voice = dynamic_cast<const SynthesizerVoice*>(synth.getVoice(index));
        REQUIRE(voice != nullptr);
        const auto& flags = voice->*member(VoiceFlags {});
        voices.add(object({ { "time", flags.haveTime }, { "magnitude", flags.haveFilter },
                { "phase", flags.haveFFTPhase }, { "playing", flags.playing } }));
    }
    return object({ { "availability", juce::Array<juce::var> { available.time, available.magnitude, available.phase } },
            { "voices", voices }, { "enablementCallCount", -1 } });
}

class Observer final : public InteractorListener {
    class Opposite final : public InteractorListener {
    public:
        explicit Opposite(Observer& owner) : owner(owner) {}
        void selectionChanged(Mesh*, const std::vector<VertexFrame>& targets) override {
            owner.capture("selection", owner.fixture.opposite(), targets);
        }
        void focusGained(Interactor*) override {
            owner.capture("focus", owner.fixture.opposite(), owner.fixture.opposite().getSelectedMovingVerts());
        }

    private:
        Observer& owner;
    };

public:
    explicit Observer(Fixture& fixture, Identities* retained = nullptr) :
            previous (fixture.input.rasterizerSnapshot())
        ,   fixture  (fixture)
        ,   opposite (*this)
        ,   retained (retained) {
        fixture.input.addListener(this);
        fixture.opposite().addListener(&opposite);
    }
    ~Observer() override {
        fixture.opposite().removeListener(&opposite);
        fixture.input.removeListener(this);
    }

    void selectionChanged(Mesh*, const std::vector<VertexFrame>& targets) override { capture("selection", fixture.input, targets); }
    void focusGained(Interactor*) override { capture("focus", fixture.input, fixture.input.getSelectedMovingVerts()); }

    // Optional append-only observation also names off-storage aliases. It never
    // inserts an object into Mesh; callers still assert actual membership.
    void appendIdentities() {
        if (retained == nullptr) {
            return;
        }
        retained->append(fixture.mesh());
        for (auto* cube : fixture.mesh().getCubes()) {
            for (auto* vertex : cube->lineVerts) {
                retained->vertices.emplace(vertex, int(retained->vertices.size()));
            }
        }
        for (auto* owner : { static_cast<Interactor*>(&fixture.input), &fixture.opposite() }) {
            for (auto* vertex : owner->getSelected()) {
                retained->vertices.emplace(vertex, int(retained->vertices.size()));
            }
            for (const auto& frame : owner->getSelectedMovingVerts()) {
                retained->vertices.emplace(frame.vert, int(retained->vertices.size()));
            }
        }
    }

    juce::Array<juce::var> callbacks;
    Rasterization::SnapshotView previous;

private:
    void capture(const char* kind, Interactor& caller, const std::vector<VertexFrame>& targets) {
        appendIdentities();
        const Identities current(fixture.mesh());
        const auto& ids = retained != nullptr ? *retained : current;
        auto& panel = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
        const int focus = panel.getCurrentInteractor() == &fixture.input ? 1
                : panel.getCurrentInteractor() == &fixture.opposite() ? 2 : 0;
        callbacks.add(object({ { "kind", kind }, { "caller", &caller == &fixture.input ? 1 : 2 },
                { "focusOwner", focus }, { "selected", selected(caller.getSelected(), ids) }, { "frames", frames(targets, ids) } }));
    }

    Fixture& fixture;
    Opposite opposite;
    Identities* retained {};
};

void evidence(Fixture& fixture, Observer& observer, const Updates& oppositeWork, const juce::String& name,
              const char* event, const juce::MouseEvent* pointer = nullptr, int dimension = -1, double requested = 0,
              const Output& target = clickOutput, const juce::var& additional = {}) {
    INFO(name);
    fixture.paint();
    const Identities ids(fixture.mesh());
    const auto raw = fixture.input.rasterizerSnapshot();
    juce::Array<juce::var> intercepts;
    for (const auto& intercept : raw.intercepts()) {
        intercepts.add(object({ { "x", double(intercept.x) }, { "y", double(intercept.y) },
                { "sharpness", double(intercept.shp) }, { "cube", ids.cube(intercept.cube) } }));
    }
    juce::Array<juce::var> pairs;
    for (const auto& pair : fixture.input.getInterceptPairs()) {
        pairs.add(object({ { "position", point({ pair.x, pair.y }) }, { "cube", ids.cube(pair.parent) },
                { "pole", pair.pole }, { "wrapped", pair.isWrapped } }));
    }
    juce::Array<juce::var> work;
    for (const auto& stage : fixture.work) {
        work.add(juce::Array<juce::var> { juce::int64(stage.updates), juce::int64(stage.reductions), juce::int64(stage.restores) });
    }
    const auto copies = MeshOperationDiagnostics::counts();
    auto& settings = fixture.repo.get<Settings>("Settings");
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    juce::Array<const juce::UndoableAction*> actions;
    watch.getUndoManager().getActionsInCurrentTransaction(actions);
    const auto bounds = fixture.surface.getViewportBounds();
    const auto zoom = fixture.surface.getZoomPanel()->rect;
    juce::Array<juce::var> paintPoints;
    for (const auto& command : fixture.recorder.commands) {
        if (command.kind != OriginalSurfaceAuthoring::Kind::Points) {
            continue;
        }
        juce::Array<juce::var> positions;
        for (const auto position : command.positions) {
            positions.add(point(position));
        }
        juce::Array<juce::var> colour;
        for (const float value : command.first.v) {
            colour.add(double(value));
        }
        paintPoints.add(object({ { "positions", positions }, { "colour", colour },
                { "diameter", double(command.pointSize) }, { "scale", command.scale } }));
    }
    juce::Array<juce::var> hidden;
    for (const int dimension : fixture.input.dims.hidden) {
        hidden.add(dimension);
    }
    const auto trace = object({ { "schemaVersion", 1 }, { "event", event },
            { "pixel", pointer != nullptr ? point({ float(pointer->x), float(pointer->y) }) : juce::var() },
            { "buttons", pointer != nullptr ? pointer->mods.getRawFlags() : 0 },
            { "dimension", dimension }, { "requested", requested },
            { "domain", int(fixture.domain) }, { "group", fixture.input.layerType }, { "primary", fixture.input.dims.x },
            { "realtime", settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) },
            { "selectWithRight", settings.getGlobalSettingValue(AppSettings::SelectWithRight) },
            { "links", juce::Array<juce::var> { settings.getGlobalSettingValue(AppSettings::LinkYellow),
                    settings.getGlobalSettingValue(AppSettings::LinkRed), settings.getGlobalSettingValue(AppSettings::LinkBlue) } },
            { "viewport", juce::Array<juce::var> { bounds.width, bounds.height, bounds.paddingLeft, bounds.paddingRight, bounds.verticalPadding } },
            { "zoom", juce::Array<juce::var> { double(zoom.x), double(zoom.y), double(zoom.w), double(zoom.h) } },
            { "dimensions", juce::Array<juce::var> { fixture.input.dims.x, fixture.input.dims.y } }, { "hidden", hidden },
            { "mesh", mesh(fixture, ids) }, { "pairs", pairs }, { "paintPoints", paintPoints },
            { "surface", interaction(fixture.input, ids) }, { "opposite", interaction(fixture.opposite(), ids) },
            { "callbacks", observer.callbacks }, { "inspector", inspector(fixture) },
            { "raw", object({ { "changed", &raw.intercepts() != &observer.previous.intercepts() },
                    { "sampleable", raw.isSampleable() }, { "wraps", raw.wrapsVertices() },
                    { "zeroIndex", raw.zeroIndex() }, { "oneIndex", raw.oneIndex() }, { "padding", raw.paddingSize() },
                    { "intercepts", intercepts }, { "x", buffer(raw.waveX()) }, { "y", buffer(raw.waveY()) } }) },
            { "updateHooks", work },
            { "oppositeUpdateHooks", juce::Array<juce::var> { juce::int64(oppositeWork.updates),
                    juce::int64(oppositeWork.reductions), juce::int64(oppositeWork.restores) } },
            { "oppositeDirectUpdateCount", -1 }, { "audio", audio(fixture) },
            { "guidePreparations", juce::int64(guides.preparationCount()) },
            { "guideWaveformPreparations", juce::int64(guides.waveformPreparationCount()) },
            { "copies", juce::Array<juce::var> { juce::int64(copies.vertexCopies), juce::int64(copies.ownerEntriesCopied),
                    juce::int64(copies.deepMeshCopies), juce::int64(copies.jsonWrites), juce::int64(copies.xmlWrites) } },
            { "history", object({ { "dirty", watch.getHaveEdited() }, { "canUndo", watch.getUndoManager().canUndo() },
                    { "canRedo", watch.getUndoManager().canRedo() }, { "currentActions", actions.size() } }) } });
    if (!additional.isVoid()) {
        trace.getDynamicObject()->setProperty("additional", additional);
    }
    observer.previous = raw;
    const auto text = juce::JSON::toString(trace);
    const auto original = juce::SystemStats::getEnvironmentVariable(target.originalEnvironment, {});
    if (original.isNotEmpty()) {
        const auto file = juce::File(original).getChildFile(name + target.extension);
        REQUIRE(file.existsAsFile());
        REQUIRE(file.loadFileAsString() == text);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable(target.evidenceEnvironment, {});
    if (output.isNotEmpty()) {
        const juce::File folder(output);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + target.extension).replaceWithText(text));
    }
    std::cout << target.label << " " << name << " selected=" << fixture.input.getSelected().size()
              << " frames=" << fixture.input.getSelectedMovingVerts().size()
              << " callbacks=" << observer.callbacks.size() << " bytes=" << text.getNumBytesAsUTF8() << '\n';
}

}
}
