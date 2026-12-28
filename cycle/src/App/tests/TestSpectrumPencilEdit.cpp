#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Voices/SynthesizerVoice.h>
#include <Inter/MorphPositioner.h>

#include "Support/OriginalSpectrumTrace.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../Updating/DynamicDetailUpdater.h"

namespace {

namespace Trace = OriginalSpectrumTrace;
constexpr auto originalEnvironment = "CYCLE_SPECTRUM_PENCIL_EDIT_ORIGINAL_DIR";
constexpr auto evidenceEnvironment = "CYCLE_SPECTRUM_PENCIL_EDIT_EVIDENCE_DIR";

struct InputAccess : Interactor {
    static auto morph() { return &InputAccess::getModPosition; }
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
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

enum class Stroke { Forward, Reverse, HitMiss, VerticalGap };

struct Route {
    const char* prefix;
    bool magnitude;
    bool realtime;
    bool selectRight;
    int links;
    Stroke stroke;
    bool active { true };
};

struct Fixture : Trace::Fixture {
    Fixture(const Route& route, Trace::Updates& opposite) : texture(panel) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = route.selectRight;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = route.realtime;
        settings.getGlobalSetting(AppSettings::LinkYellow) = (route.links & 1) != 0;
        settings.getGlobalSetting(AppSettings::LinkRed) = (route.links & 2) != 0;
        settings.getGlobalSetting(AppSettings::LinkBlue) = (route.links & 4) != 0;
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            library.setCurrentIndex(group, 0);
        }
        for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
            repo.get<GraphicRasterizer>(name).setNoiseSeed(713);
        }
        repo.get<MainPanel>("MainPanel").setPrimaryDimension(Vertex::Time, true);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
        mode(route.magnitude);
        if (!route.active) {
            REQUIRE(repo.get<OscillatorLayerState>("OscillatorLayerState").setActive(interactor.layerType, 0, false));
            REQUIRE(products.prepare(58).status == GraphicProductsSource::Status::Ready);
            REQUIRE(SpectrumGraphicSource(repo).prepareCrossSection().status == SpectrumGraphicSource::Status::Ready);
            interactor.performUpdate(Update);
        }
        settings.getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
        interactor.resetFinalSelection();
        Trace::settleSelection(*this);
        interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
        watch().reset();
    }
    Mesh& mesh() { return *interactor.getMesh(); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    bool pending() { return (interactor.*InputAccess::transform()).isPending(); }
    Trace::SelectionTexture texture;
};

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> pixel, juce::Point<int> start, int flags) {
    const juce::ModifierKeys modifiers(flags);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, pixel != start };
}

ResponsiveUndoableAction& currentAction(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* action = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(action != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(action);
}

void drain(Fixture& fixture, ResponsiveUndoableAction& action) {
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    Trace::settleSelection(fixture);
    action.handleUpdateNowIfNeeded();
    Trace::settleSelection(fixture);
}

ResponsiveUndoableAction& seedDelay(Fixture& fixture) {
    auto& controls = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* slider = controls.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(slider != nullptr);
    controls.sliderDragStarted(slider);
    slider->setValue(slider->getValue() < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    controls.sliderValueChanged(slider);
    controls.sliderDragEnded(slider);
    controls.handleUpdateNowIfNeeded();
    auto& action = currentAction(fixture);
    drain(fixture, action);
    return action;
}

void point(juce::MemoryOutputStream& bytes, Vertex2 value) {
    bytes.writeFloat(value.x);
    bytes.writeFloat(value.y);
}

enum class StorageObservation { Null = 0, CurrentMesh = 1, ForeignCache = 2 };

template<class Element>
void reference(juce::MemoryOutputStream& bytes, const std::vector<Element*>& storage, const Element* value) {
    const auto found = std::find(storage.begin(), storage.end(), value);
    const auto state = value == nullptr ? StorageObservation::Null
            : found != storage.end() ? StorageObservation::CurrentMesh : StorageObservation::ForeignCache;
    bytes.writeInt(int(state));
    bytes.writeInt(state == StorageObservation::CurrentMesh ? int(found - storage.begin()) : -1);
}

void evidence(Fixture& fixture, Trace::SelectionObserver& observer, const Trace::Updates& opposite,
              const std::array<std::uint64_t, 13>& baseline, const juce::String& name,
              int event, const juce::MouseEvent& physical) {
    Trace::selectionEvidence(fixture, observer, opposite, baseline, name, event,
            physical.getPosition(), physical.mods.getRawFlags(), -1, 0, originalEnvironment, evidenceEnvironment);
    auto& input = fixture.interactor;
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const auto* frames : { &input.state.singleXY, &input.state.singleHorz,
                               &input.state.singleAll, &input.state.selectedFrame }) {
        bytes.writeInt(int(frames->size()));
        for (const auto& frame : *frames) {
            bytes.writeInt(Trace::storageIndex(fixture.mesh(), frame.vert));
            point(bytes, frame.origin);
            point(bytes, frame.lastValid);
        }
    }
    for (const auto value : { input.state.currentMouse, input.state.lastMouse, input.state.start }) {
        point(bytes, value);
    }
    bytes.writeFloat(input.state.realValues[PanelState::PencilSmooth]);
    bytes.writeInt(int(input.pencilPath.size()));
    for (const auto value : input.pencilPath) {
        point(bytes, value);
    }
    for (const bool value : input.state.flags) {
        bytes.writeInt(value);
    }
    for (const bool value : input.state.mouseFlags) {
        bytes.writeInt(value);
    }
    bytes.writeInt(fixture.pending());
    const auto owner = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (input.*InputAccess::morph())(true);
    auto& rasterizer = fixture.repo.get<GraphicRasterizer>(input.layerType == LayerGroups::GroupSpect
            ? "SpectRasterizer" : "PhaseRasterizer");
    const auto graphical = rasterizer.getMorphPosition();
    for (const auto* morph : { &owner, &interaction, &graphical }) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
            bytes.writeFloat(morph->depthAt(dimension));
        }
    }
    bytes.writeInt(rasterizer.getRequest().lowResCurves);
    bytes.writeInt(input.rasterizerSnapshot().wrapsVertices());
    bytes.writeInt(input.isCurrentMeshActive());
    bytes.writeInt(fixture.panel.getLayerScratchChannel());
    bytes.writeFloat(input.vertexLimits[Vertex::Amp].getStart());
    bytes.writeFloat(input.vertexLimits[Vertex::Amp].getEnd());
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (const auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                             updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    auto* oppositeInput = input.getOppositeInteractor();
    reference(bytes, fixture.mesh().getVerts(), oppositeInput->state.currentVertex);
    reference(bytes, fixture.mesh().getCubes(), oppositeInput->state.currentCube);
    point(bytes, oppositeInput->state.currentMouse);
    {
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        const juce::ScopedLock lock(visual.getCalculationLock());
        const auto& columns = visual.getFreqColumns();
        REQUIRE_FALSE(columns.empty());
        const int index = SpectrumGraphicSource::displayedColumnIndex(
                fixture.repo.get<PlaybackPanel>("PlaybackPanel").getProgress(), columns.size());
        bytes.writeInt(index);
        const auto& column = columns[std::size_t(index)];
        bytes.writeInt(column.size());
        bytes.writeFloat(column.x);
        bytes.writeFloat(column.averagePower);
        bytes.writeInt(column.latency);
        bytes.writeInt(column.midiKey);
        for (int sample = 0; sample < column.size(); ++sample) {
            bytes.writeFloat(column[sample]);
        }
    }
    const auto availability = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
    for (const bool value : { availability.time, availability.magnitude, availability.phase }) {
        bytes.writeInt(value);
    }
    const auto& synth = fixture.repo.get<SynthAudioSource>("SynthAudioSource").synth;
    bytes.writeInt(synth.getNumVoices());
    for (int index = 0; index < synth.getNumVoices(); ++index) {
        const auto* voice = dynamic_cast<const SynthesizerVoice*>(synth.getVoice(index));
        REQUIRE(voice != nullptr);
        const auto& flags = voice->*member(VoiceFlags {});
        for (const bool value : { flags.haveTime, flags.haveFilter, flags.haveFFTPhase, flags.playing }) {
            bytes.writeInt(value);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".pencil.bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (output.isNotEmpty()) {
        const auto file = juce::File(output).getChildFile(name + ".pencil.bin");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "SpectrumPencil " << name << " path=" << input.pencilPath.size()
              << " retained=" << input.state.flags[PanelState::DidMeshChange]
              << " incremental=" << input.state.flags[PanelState::DidIncrementalMeshChange]
              << " rawUpdates=" << fixture.work[input.layerType == LayerGroups::GroupSpect ? 1 : 2].updates
              << " pending=" << fixture.pending() << '\n';
}

std::array<juce::Point<int>, 3> stroke(Fixture& fixture, Stroke kind) {
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    std::vector<int> visible;
    for (const auto& intercept : snapshot.intercepts()) {
        const int x = Trace::selectionPixel(fixture, intercept.x, 0.5f).x;
        if (intercept.cube != nullptr && x >= 12 && x <= 588) {
            visible.push_back(x);
        }
    }
    REQUIRE(visible.size() >= 2);
    std::sort(visible.begin(), visible.end());
    const int low = visible.front() - 6;
    const int high = visible.back() + 6;
    const auto at = [&](int x, float amplitude) {
        return juce::Point<int>(x, Trace::selectionPixel(fixture, 0.5f, amplitude).y);
    };
    if (kind == Stroke::Forward) {
        return { at(low, 0.2f), at((low + high) / 2, 0.8f), at(high, 0.4f) };
    }
    if (kind == Stroke::Reverse) {
        REQUIRE(visible.size() >= 3);
        // Leave the first reverse endpoint just beyond an actual intercept so
        // the next smoothed segment crosses it instead of remaining in a gap.
        return { at(high, 0.4f), at(visible[visible.size() / 2] + 2, 0.7f), at(low, 0.2f) };
    }
    if (kind == Stroke::HitMiss) {
        for (std::size_t index = 1; index < visible.size(); ++index) {
            if (visible[index] - visible[index - 1] >= 36) {
                const int hit = visible[index - 1];
                return { at(hit - 8, 0.2f), at(hit + 8, 0.8f), at(hit + 20, 0.45f) };
            }
        }
        FAIL("The real Spectrum needs a prepared intercept followed by a visible gap");
    }
    int x = (low + high) / 2;
    while (std::any_of(snapshot.intercepts().begin(), snapshot.intercepts().end(), [&](const auto& intercept) {
        return intercept.x == fixture.panel.invertScaleX(x);
    })) {
        REQUIRE(++x < 590);
    }
    return { at(x, 0.2f), at(x, 0.6f), at(x, 0.85f) };
}

void run(const Route& route) {
    Trace::Updates opposite;
    Fixture fixture(route, opposite);
    auto& delay = seedDelay(fixture);
    const auto baseline = fixture.counts();
    Trace::SelectionObserver observer(fixture);
    const auto before = Trace::selectionValues(fixture);
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    const auto positions = stroke(fixture, route.stroke);
    const int button = route.selectRight ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
    const juce::String prefix(route.prefix);
    const auto record = [&](const juce::String& suffix, int event, const juce::MouseEvent& physical) {
        evidence(fixture, observer, opposite, baseline, prefix + suffix, event, physical);
    };
    const auto hovered = pointer(fixture, positions[0], positions[0], 0);
    fixture.interactor.mouseMove(hovered);
    record("-before", 1, hovered);
    const auto copies = MeshOperationDiagnostics::counts();
    const auto down = pointer(fixture, positions[0], positions[0], button);
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::PaintingEdit);
    REQUIRE(fixture.pending());
    REQUIRE(fixture.interactor.pencilPath.empty());
    REQUIRE(Trace::selectionValues(fixture) == before);
    record("-down", 2, down);
    auto previous = before;
    for (int update = 1; update <= 2; ++update) {
        const auto event = pointer(fixture, positions[std::size_t(update)], positions[0], button);
        fixture.interactor.mouseDrag(event);
        const auto after = Trace::selectionValues(fixture);
        REQUIRE(fixture.interactor.pencilPath.size() == std::size_t(update + 1));
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        for (std::size_t index = 0; index < after.size(); ++index) {
            for (const int dimension : { Vertex::Time, Vertex::Phase, Vertex::Red, Vertex::Blue, Vertex::Curve }) {
                REQUIRE(std::memcmp(&after[index][dimension], &before[index][dimension], sizeof(float)) == 0);
            }
        }
        if (route.stroke == Stroke::VerticalGap || (route.stroke == Stroke::HitMiss && update == 2)) {
            REQUIRE(after == previous);
        } else {
            REQUIRE(after != previous);
        }
        previous = after;
        record("-move" + juce::String(update) + "-sync", 9, event);
        Trace::settleSelection(fixture);
        record("-move" + juce::String(update) + "-ui", 4, event);
    }
    const auto endpoint = fixture.interactor.state.currentMouse;
    const auto rawBeforeUp = fixture.interactor.rasterizerSnapshot();
    const auto up = pointer(fixture, positions[2].translated(75, 37), positions[0], 0);
    fixture.interactor.mouseUp(up);
    REQUIRE(fixture.interactor.state.currentMouse == endpoint);
    REQUIRE(fixture.interactor.pencilPath.empty());
    REQUIRE_FALSE(fixture.pending());
    const auto shaped = Trace::selectionValues(fixture);
    const bool changed = shaped != before;
    REQUIRE(changed == (route.stroke != Stroke::VerticalGap));
    if (route.stroke == Stroke::HitMiss) {
        REQUIRE(shaped == previous);
        const auto rawAfterUp = fixture.interactor.rasterizerSnapshot();
        REQUIRE((&rawAfterUp.intercepts() != &rawBeforeUp.intercepts()) == !route.active);
    }
    record("-release-sync", 3, up);
    Trace::settleSelection(fixture);
    record("-release-ui", 4, up);
    auto& committed = currentAction(fixture);
    REQUIRE((&committed != &delay) == changed);
    drain(fixture, committed);
    record("-release-action", 4, up);
    if (changed) {
        fixture.watch().undo();
        REQUIRE(Trace::selectionValues(fixture) == before);
        record("-undo-sync", 6, up);
        drain(fixture, committed);
        record("-undo-ui", 4, up);
    }
    fixture.watch().undo();
    drain(fixture, delay);
    REQUIRE(Trace::selectionValues(fixture) == before);
    record("-delay-undo-ui", 6, up);
    fixture.watch().redo();
    drain(fixture, delay);
    REQUIRE(Trace::selectionValues(fixture) == before);
    record("-delay-redo-ui", 7, up);
    if (changed) {
        fixture.watch().redo();
        REQUIRE(Trace::selectionValues(fixture) == shaped);
        record("-redo-sync", 7, up);
        drain(fixture, committed);
        record("-redo-ui", 4, up);
    }
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
}

}

TEST_CASE("Original Spectrum Pencil Edit preserves path source intent physical completion and composed inverse history",
          "[cycle][original-spectrum-pencil-edit]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const std::array<Route, 5> routes {{
        { "magnitude-forward-rt0-right0-links7", true, false, false, 7, Stroke::Forward },
        { "phase-reverse-rt1-right1-links0", false, true, true, 0, Stroke::Reverse },
        { "magnitude-hit-miss-rt1-right0-links0", true, true, false, 0, Stroke::HitMiss },
        { "magnitude-hit-miss-inactive-rt1-right0-links0", true, true, false, 0, Stroke::HitMiss, false },
        { "phase-vertical-gap-rt0-right1-links7", false, false, true, 7, Stroke::VerticalGap }
    }};
    for (const auto& route : routes) {
        DYNAMIC_SECTION(route.prefix) {
            run(route);
        }
    }
}
