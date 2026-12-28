#include <algorithm>
#include <array>
#include <cstring>
#include <set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Voices/SynthesizerVoice.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MorphPositioner.h>

#include "Support/OriginalSpectrumTrace.h"
#include "../CycleMorphDocument.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../Updating/DynamicDetailUpdater.h"

namespace {

namespace Trace = OriginalSpectrumTrace;
using Values = std::array<float, Vertex::numElements>;

constexpr auto originalEnvironment = "CYCLE_SPECTRUM_DRAG_ORIGINAL_DIR";
constexpr auto evidenceEnvironment = "CYCLE_SPECTRUM_DRAG_EVIDENCE_DIR";

struct InteractionAccess : Interactor {
    static auto morph() { return &InteractionAccess::getModPosition; }
};

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct SelectedLines {
    using Type = std::set<VertCube*> CollisionDetector::*;
    friend Type member(SelectedLines);
};

struct ComparisonCount {
    using Type = int CollisionDetector::*;
    friend Type member(ComparisonCount);
};

struct VoiceFlags {
    using Type = SynthFlag SynthesizerVoice::*;
    friend Type member(VoiceFlags);
};

template struct PrivateRead<SelectedLines, &CollisionDetector::selectedLines>;
template struct PrivateRead<ComparisonCount, &CollisionDetector::numMeshCubes>;
template struct PrivateRead<VoiceFlags, &SynthesizerVoice::flags>;

struct Fixture : Trace::Fixture {
    Fixture(bool magnitude, bool realtime, Trace::Updates& opposite, int links = 7,
            bool active = true, bool right = false) :
            texture (panel) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = right;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
        settings.getGlobalSetting(AppSettings::LinkYellow) = (links & 1) != 0;
        settings.getGlobalSetting(AppSettings::LinkRed) = (links & 2) != 0;
        settings.getGlobalSetting(AppSettings::LinkBlue) = (links & 4) != 0;
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            library.setCurrentIndex(group, 0);
        }
        for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
            repo.get<GraphicRasterizer>(name).setNoiseSeed(713);
        }
        repo.get<MainPanel>("MainPanel").setPrimaryDimension(Vertex::Time, true);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
        mode(magnitude);
        if (!active) {
            REQUIRE(repo.get<OscillatorLayerState>("OscillatorLayerState").setActive(interactor.layerType, 0, false));
            REQUIRE(products.prepare(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            REQUIRE(SpectrumGraphicSource(repo).prepareCrossSection().status == SpectrumGraphicSource::Status::Ready);
            interactor.performUpdate(Update);
        }
        interactor.resetFinalSelection();
        Trace::settleSelection(*this);
        interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
        repo.get<EditWatcher>("EditWatcher").reset();
    }

    Mesh& mesh() { return *interactor.getMesh(); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    Trace::SelectionTexture texture;
};

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> pixel, juce::Point<int> start,
                         int button, int keys = 0) {
    const juce::ModifierKeys modifiers(button | keys);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, pixel != start };
}

juce::Point<int> ordinaryHit(Fixture& fixture, float phase) {
    for (const float amplitude : { 0.35f, 0.03f, 0.97f }) {
        const auto pixel = Trace::selectionPixel(fixture, phase, amplitude);
        fixture.interactor.mouseMove(pointer(fixture, pixel, pixel, 0));
        const auto& state = fixture.interactor.state;
        if (state.currentVertex != nullptr && state.currentCube != nullptr
                && !state.mouseFlags[PanelState::WithinReshapeThresh]
                && state.values[PanelState::HighlitCorner] < 0) {
            return pixel;
        }
    }
    FAIL("The actual Spectrum must expose an ordinary point selection at this Phase");
    return {};
}

ResponsiveUndoableAction& currentAction(EditWatcher& watcher) {
    juce::Array<const juce::UndoableAction*> actions;
    watcher.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    auto* action = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(action != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(action);
}

ResponsiveUndoableAction& priorDelay(Fixture& fixture) {
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* slider = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(slider != nullptr);
    parameters.sliderDragStarted(slider);
    slider->setValue(slider->getValue() < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    parameters.sliderValueChanged(slider);
    parameters.sliderDragEnded(slider);
    parameters.handleUpdateNowIfNeeded();
    auto& action = currentAction(fixture.watch());
    action.handleUpdateNowIfNeeded();
    Trace::settleSelection(fixture);
    return action;
}

void requireFrames(const std::vector<VertexFrame>& frames, const juce::Array<Vertex*>& expected) {
    REQUIRE(frames.size() == std::size_t(expected.size()));
    for (int index = 0; index < expected.size(); ++index) {
        REQUIRE(frames[std::size_t(index)].vert == expected[index]);
    }
}

void writePoint(juce::MemoryOutputStream& bytes, Vertex2 point) {
    bytes.writeFloat(point.x);
    bytes.writeFloat(point.y);
}

void writeFrames(juce::MemoryOutputStream& bytes, Fixture& fixture, const std::vector<VertexFrame>& frames) {
    bytes.writeInt(int(frames.size()));
    for (const auto& frame : frames) {
        bytes.writeInt(Trace::storageIndex(fixture.mesh(), frame.vert));
        writePoint(bytes, frame.origin);
        writePoint(bytes, frame.lastValid);
    }
}

void dragEvidence(Fixture& fixture, Trace::SelectionObserver& observer, const Trace::Updates& opposite,
                  const std::array<std::uint64_t, 13>& baseline, const juce::String& name,
                  int event, juce::Point<int> pixel = {}, int flags = 0) {
    Trace::selectionEvidence(fixture, observer, opposite, baseline, name, event, pixel, flags, -1, 0,
            originalEnvironment, evidenceEnvironment);
    auto& input = fixture.interactor;
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const auto* frames : { &input.state.singleXY, &input.state.singleHorz,
                               &input.state.singleAll, &input.state.selectedFrame }) {
        writeFrames(bytes, fixture, *frames);
    }
    for (const auto point : { input.state.currentMouse, input.state.lastMouse, input.state.start }) {
        writePoint(bytes, point);
    }
    const auto raw = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (input.*InteractionAccess::morph())(true);
    const auto graphical = input.getMorphPosition();
    for (const auto* morph : { &raw, &interaction, &graphical }) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
            bytes.writeFloat(morph->depthAt(dimension));
        }
    }
    const auto limits = input.getVertexPhaseLimits(input.state.currentVertex);
    bytes.writeFloat(limits.getStart());
    bytes.writeFloat(limits.getEnd());
    bytes.writeInt(fixture.panel.getLayerScratchChannel());
    bytes.writeInt(int(input.rasterizerSnapshot().wrapsVertices()));
    bytes.writeInt(int(input.isCurrentMeshActive()));
    for (const int key : { PanelState::DidMeshChange, PanelState::DidIncrementalMeshChange,
                           PanelState::LoweredRes, PanelState::SimpleRepaint }) {
        bytes.writeInt(input.state.flags[key]);
    }
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (const auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                             updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    const auto& selectedCubes = input.getCollisionDetector().*member(SelectedLines {});
    std::vector<int> colliderIds;
    for (const auto* cube : selectedCubes) {
        const auto& cubes = fixture.mesh().getCubes();
        const auto found = std::find(cubes.begin(), cubes.end(), cube);
        REQUIRE(found != cubes.end());
        colliderIds.push_back(int(found - cubes.begin()));
    }
    std::sort(colliderIds.begin(), colliderIds.end());
    bytes.writeInt(int(colliderIds.size()));
    for (const int id : colliderIds) {
        bytes.writeInt(id);
    }
    bytes.writeInt(input.getCollisionDetector().*member(ComparisonCount {}));
    const auto availability = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
    for (const bool value : { availability.time, availability.magnitude, availability.phase }) {
        bytes.writeInt(value);
    }
    auto& synth = fixture.repo.get<SynthAudioSource>("SynthAudioSource").synth;
    bytes.writeInt(synth.getNumVoices());
    for (int index = 0; index < synth.getNumVoices(); ++index) {
        const auto* voice = dynamic_cast<const SynthesizerVoice*>(synth.getVoice(index));
        REQUIRE(voice != nullptr);
        const auto& state = voice->*member(VoiceFlags {});
        for (const bool value : { state.haveTime, state.haveFilter, state.haveFFTPhase, state.playing }) {
            bytes.writeInt(value);
        }
    }
    {
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        const juce::ScopedLock lock(visual.getCalculationLock());
        for (const auto* columns : { &visual.getTimeColumns(), &visual.getFreqColumns() }) {
            bytes.writeInt(int(columns->size()));
            for (const auto& column : *columns) {
                bytes.writeInt(column.size());
                bytes.writeFloat(column.x);
                bytes.writeFloat(column.averagePower);
                bytes.writeInt(column.latency);
                bytes.writeInt(column.midiKey);
                for (int index = 0; index < column.size(); ++index) {
                    bytes.writeFloat(column[index]);
                }
            }
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".drag.bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto directory = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (directory.isNotEmpty()) {
        const auto file = juce::File(directory).getChildFile(name + ".drag.bin");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "SpectrumDrag " << name << " xy=" << input.state.singleXY.size()
              << " horizontal=" << input.state.singleHorz.size() << " all=" << input.state.singleAll.size()
              << " intent=" << input.state.flags[PanelState::DidIncrementalMeshChange]
              << " collisionSelected=" << colliderIds.size()
              << " comparisons=" << input.getCollisionDetector().*member(ComparisonCount {}) << '\n';
}

ResponsiveUndoableAction* complete(Fixture& fixture, Trace::SelectionObserver& observer, Trace::Updates& opposite,
              const std::array<std::uint64_t, 13>& baseline, const juce::String& prefix,
              juce::Point<int> start, const std::array<juce::Point<int>, 2>& positions,
              int button, const std::array<int, 2>& keys, const std::vector<Values>& before) {
    const auto diagnostics = MeshOperationDiagnostics::counts();
    const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    const auto bakes = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
    for (std::size_t index = 0; index < positions.size(); ++index) {
        fixture.interactor.mouseDrag(pointer(fixture, positions[index], start, button, keys[index]));
        REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingVertex);
        const auto phase = prefix + "-move" + juce::String(int(index + 1));
        dragEvidence(fixture, observer, opposite, baseline, phase + "-sync", 9, positions[index], button | keys[index]);
        Trace::settleSelection(fixture);
        dragEvidence(fixture, observer, opposite, baseline, phase + "-ui", 4, positions[index], button | keys[index]);
    }
    const auto moved = Trace::selectionValues(fixture);
    for (std::size_t index = 0; index < moved.size(); ++index) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue, Vertex::Curve }) {
            REQUIRE(moved[index][dimension] == before[index][dimension]);
        }
    }
    fixture.interactor.mouseUp(pointer(fixture, positions.back(), start, 0, keys.back()));
    dragEvidence(fixture, observer, opposite, baseline, prefix + "-release-sync", 3, positions.back(), keys.back());
    Trace::settleSelection(fixture);
    dragEvidence(fixture, observer, opposite, baseline, prefix + "-release-ui", 4, positions.back(), keys.back());
    ResponsiveUndoableAction* action {};
    if (moved != before) {
        action = &currentAction(fixture.watch());
        action->handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
        dragEvidence(fixture, observer, opposite, baseline, prefix + "-release-action", 4);
        fixture.watch().undo();
        REQUIRE(Trace::selectionValues(fixture) == before);
        dragEvidence(fixture, observer, opposite, baseline, prefix + "-undo-sync", 8);
        action->handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
        dragEvidence(fixture, observer, opposite, baseline, prefix + "-undo-ui", 4);
        fixture.watch().redo();
        REQUIRE(Trace::selectionValues(fixture) == moved);
        action->handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
        dragEvidence(fixture, observer, opposite, baseline, prefix + "-redo-ui", 4);
    }
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(after.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(after.xmlWrites == diagnostics.xmlWrites);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == bakes);
    return action;
}

}

TEST_CASE("Original Spectrum point drag preserves cached frames two moves and independent Delay history",
          "[cycle][spectrum-point-drag][original-spectrum-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool magnitude : { true, false }) {
        for (const bool realtime : { false, true }) {
            CAPTURE(magnitude, realtime);
            Trace::Updates opposite;
            Fixture fixture(magnitude, realtime, opposite);
            Trace::SelectionObserver observer(fixture);
            auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
            const double originalDelay = delay.commandValue(CycDelay::Feedback);
            auto& prior = priorDelay(fixture);
            REQUIRE(delay.commandValue(CycDelay::Feedback) != originalDelay);
            const auto baseline = fixture.counts();
            const auto before = Trace::selectionValues(fixture);
            const auto prefix = juce::String(magnitude ? "magnitude" : "phase") + "-drag-rt" + juce::String(int(realtime));
            const auto hover = Trace::selectionPixel(fixture, 0.08f, 0.97f);
            const auto press = Trace::selectionPixel(fixture, 0.42f, 0.97f);
            fixture.interactor.mouseMove(pointer(fixture, hover, hover, 0));
            auto* cached = fixture.interactor.state.currentVertex;
            REQUIRE(cached != nullptr);
            REQUIRE_FALSE(fixture.interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
            const auto frames = fixture.interactor.getVerticesToMove(fixture.interactor.state.currentCube, cached);
            dragEvidence(fixture, observer, opposite, baseline, prefix + "-before", 1, hover);
            fixture.interactor.mouseDown(pointer(fixture, press, press, juce::ModifierKeys::leftButtonModifier));
            REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
            REQUIRE(fixture.interactor.getSelected() == std::vector<Vertex*> { cached });
            REQUIRE(fixture.interactor.state.currentVertex != cached);
            requireFrames(fixture.interactor.state.singleXY, frames);
            requireFrames(fixture.interactor.state.singleAll, frames);
            REQUIRE(fixture.interactor.state.singleHorz.empty());
            REQUIRE(Trace::selectionValues(fixture) == before);
            dragEvidence(fixture, observer, opposite, baseline, prefix + "-down", 2, press,
                    juce::ModifierKeys::leftButtonModifier);
            auto* coordinate = complete(fixture, observer, opposite, baseline, prefix, press,
                    { press.translated(13, -9), press.translated(24, -17) },
                    juce::ModifierKeys::leftButtonModifier, { 0, 0 }, before);
            REQUIRE(coordinate != nullptr);
            REQUIRE(Trace::selectionValues(fixture) != before);
            // Return through the coordinate row, then the older Delay row. Its
            // real action owns its async phase; no global queue is fabricated.
            fixture.watch().undo();
            coordinate->handleUpdateNowIfNeeded();
            Trace::settleSelection(fixture);
            fixture.watch().undo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            prior.handleUpdateNowIfNeeded();
            Trace::settleSelection(fixture);
            REQUIRE(delay.commandValue(CycDelay::Feedback) == originalDelay);
            REQUIRE(Trace::selectionValues(fixture) == before);
            dragEvidence(fixture, observer, opposite, baseline, prefix + "-prior-delay-undo-ui", 8);
        }
    }
}

TEST_CASE("Original Spectrum point drag records real unlinked pressure and inactive right-button modifiers",
          "[cycle][spectrum-point-drag][original-spectrum-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool inactive : { false, true }) {
        CAPTURE(inactive);
        Trace::Updates opposite;
        Fixture fixture(true, true, opposite, 0, !inactive, inactive);
        Trace::SelectionObserver observer(fixture);
        auto& settings = fixture.repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SnapMode) = inactive;
        const auto start = ordinaryHit(fixture, 0.42f);
        REQUIRE(fixture.interactor.state.currentVertex != nullptr);
        REQUIRE_FALSE(fixture.interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
        const auto before = Trace::selectionValues(fixture);
        const auto baseline = fixture.counts();
        const auto prefix = juce::String(inactive ? "magnitude-inactive-right-snap" : "magnitude-pressure") + "-links0";
        const int button = inactive ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
        dragEvidence(fixture, observer, opposite, baseline, prefix + "-before", 1, start);
        fixture.interactor.mouseDown(pointer(fixture, start, start, button));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.state.singleXY.size() == 1);
        dragEvidence(fixture, observer, opposite, baseline, prefix + "-down", 2, start, button);
        if (inactive) {
            complete(fixture, observer, opposite, baseline, prefix, start,
                    { start.translated(17, -15), start.translated(31, -25) }, button,
                    { juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier,
                      juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier }, before);
        } else {
            complete(fixture, observer, opposite, baseline, prefix, start,
                    { start.translated(-240, -19), start.translated(-480, -31) }, button, { 0, 0 }, before);
        }
    }
}
