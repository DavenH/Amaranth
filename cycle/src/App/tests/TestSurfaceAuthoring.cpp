#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/PathRepo.h>
#include <Design/Updating/Updater.h>

#include "Support/OriginalSurfaceFixture.h"
#include "../CycleMeshLibraryConfig.h"
#include "../MeshPresetCatalog.h"
#include "../SourceMeshChooserSession.h"
#include "../../Audio/Effects/AudioEffect.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/SpectrumInter2D.h"
#include "../../Inter/SpectrumInter3D.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../Inter/WaveformInter3D.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/VertexPanels/Spectrum2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VisualDsp.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

using OriginalSurfaceAuthoring::Kind;
using OriginalSurfaceAuthoring::Recorder;
using OriginalSurfaceAuthoring::Resources;

using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::InteractionAccess;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;
using OriginalSurfaceAuthoring::interaction;
using OriginalSurfaceAuthoring::morph;
using OriginalSurfaceAuthoring::point;
using OriginalSurfaceAuthoring::rectangle;
using OriginalSurfaceAuthoring::writeMesh;

void writeEvidence(const juce::MemoryOutputStream& bytes, const juce::String& name) {
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_AUTHORING_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_AUTHORING_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name).replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
}

void evidence(Fixture& fixture, const juce::String& name, Mesh* candidate = nullptr) {
    INFO(name);
    fixture.paint();
    auto& mesh = fixture.mesh();
    const Identities ids(mesh, candidate);
    auto& settings = fixture.repo.get<Settings>("Settings");
    auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
    const auto bounds = fixture.surface.getViewportBounds();
    const auto zoom = fixture.surface.getZoomPanel()->rect;
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const int value : { int(fixture.domain), fixture.input.layerType,
            settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis),
            settings.getGlobalSettingValue(AppSettings::ViewStage),
            settings.getGlobalSettingValue(AppSettings::DrawScales),
            settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover),
            settings.getGlobalSettingValue(AppSettings::PointSizeScale),
            fixture.input.dims.x, fixture.input.dims.y, fixture.input.dims.numHidden(),
            int(fixture.input.rasterizerWrapsVertices()), fixture.wave.getWidth(), fixture.wave.getWindowWidthPixels(),
            visual.getEnvelopeResolution(), int(visual.getTimeColumns().size()), int(visual.getFreqColumns().size()),
            bounds.width, bounds.height, bounds.paddingLeft, bounds.paddingRight, bounds.verticalPadding,
            fixture.surface.getLayerScratchChannel(), int(fixture.surface.isScratchApplicable()),
            int(fixture.surface.isSpeedApplicable()), int(fixture.surface.isMouseOver()) }) {
        bytes.writeInt(value);
    }
    for (const int hidden : fixture.input.dims.hidden) {
        bytes.writeInt(hidden);
    }
    for (const float value : { zoom.x, zoom.y, zoom.w, zoom.h }) {
        bytes.writeFloat(value);
    }
    morph(bytes, fixture.input.getMorphPosition());
    morph(bytes, (fixture.input.*InteractionAccess::morph())(true));
    auto& synth = fixture.repo.get<SynthAudioSource>("SynthAudioSource");
    bytes.writeFloat(synth.getVoiceLengthSeconds());
    for (const int effect : { EffectTypes::TypeWaveshaper, EffectTypes::TypeIrModeller, EffectTypes::TypeDelay,
                              EffectTypes::TypeReverb, EffectTypes::TypeUnison, EffectTypes::TypeEqualizer }) {
        const auto* instance = synth.getDspEffect(effect);
        bytes.writeInt(instance != nullptr ? int(instance->isEnabled()) : -1);
    }
    for (const auto* raw : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
        auto& rasterizer = fixture.repo.get<GraphicRasterizer>(raw);
        bytes.writeInt(rasterizer.getNoiseSeed());
        bytes.writeInt(int(rasterizer.isDetailReduced()));
        morph(bytes, rasterizer.getMorphPosition());
    }
    auto& stages = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (const auto* stage : { stages.getTimeProcessor(), stages.getEnvProcessor(),
                               stages.getFFTProcessor(), stages.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(int(detail->isDetailReduced()));
    }
    const int channel = fixture.surface.getLayerScratchChannel();
    auto& paths = fixture.repo.get<PathRepo>("PathRepo");
    const juce::ScopedLock pathLock(paths.getLock());
    const auto scratch = paths.getScratchContext(channel).panelBuffer;
    const auto canonicalScratch = visual.getScratchContext(channel).panelBuffer;
    bytes.writeInt(scratch.size());
    bytes.writeInt(int(scratch.get() == canonicalScratch.get()));
    for (int index = 0; index < scratch.size(); ++index) {
        bytes.writeFloat(scratch[index]);
    }
    writeMesh(bytes, mesh, ids);
    const auto& pairs = fixture.input.getInterceptPairs();
    bytes.writeInt(int(pairs.size()));
    int wrapped = 0;
    for (const auto& pair : pairs) {
        point(bytes, { pair.x, pair.y });
        bytes.writeInt(ids.cube(pair.parent));
        bytes.writeInt(int(pair.pole));
        bytes.writeInt(int(pair.isWrapped));
        wrapped += pair.isWrapped;
    }
    interaction(bytes, fixture.input, ids);
    interaction(bytes, fixture.opposite(), ids);
    bytes.writeInt(int(fixture.recorder.commands.size()));
    int strips = 0;
    int tags = 0;
    for (const auto& command : fixture.recorder.commands) {
        bytes.writeInt(int(command.kind));
        bytes.writeInt(int(command.scale));
        bytes.writeInt(int(command.lineSmoothing));
        bytes.writeFloat(command.width);
        bytes.writeFloat(command.pointSize);
        for (const auto colour : { command.first, command.last }) {
            for (const float value : colour.v) {
                bytes.writeFloat(value);
            }
        }
        bytes.writeInt(int(command.positions.size()));
        for (const auto position : command.positions) {
            point(bytes, position);
        }
        bytes.writeInt(command.textureRole);
        rectangle(bytes, command.target);
        rectangle(bytes, command.source);
        strips += command.kind == Kind::Strip;
        tags += command.kind == Kind::Texture && command.textureRole == 5;
    }
    for (const auto& work : fixture.work) {
        bytes.writeInt64(juce::int64(work.updates));
        bytes.writeInt64(juce::int64(work.reductions));
        bytes.writeInt64(juce::int64(work.restores));
    }
    auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    bytes.writeInt64(juce::int64(guides.preparationCount()));
    bytes.writeInt64(juce::int64(guides.waveformPreparationCount()));
    const auto copies = MeshOperationDiagnostics::counts();
    for (const auto count : { copies.vertexCopies, copies.ownerEntriesCopied, copies.deepMeshCopies,
                              copies.jsonWrites, copies.xmlWrites }) {
        bytes.writeInt64(juce::int64(count));
    }
    writeEvidence(bytes, name + ".bin");
    std::cout << "SurfaceOriginal " << name << " pairs=" << pairs.size() << " wrapped=" << wrapped
              << " strips=" << strips << " tags=" << tags << " commands=" << fixture.recorder.commands.size()
              << " width=" << fixture.wave.getWidth() << "/" << fixture.wave.getWindowWidthPixels()
              << " canonical=" << visual.getEnvelopeResolution() << " bytes=" << bytes.getDataSize() << '\n';
}

void previewEvidence(Fixture& fixture, const juce::String& name, Mesh& candidate,
        const juce::String& candidateFile, SourceMeshChooserSession& chooser,
        SourceMeshChooserSession::Token token, int event) {
    INFO(name);
    evidence(fixture, name, &candidate);
    auto& durable = fixture.mesh();
    const Identities ids(durable, &candidate);
    const auto role = [&](Mesh* mesh) {
        if (mesh == nullptr) {
            return -1;
        }
        REQUIRE((mesh == &durable || mesh == &candidate));
        return mesh == &durable ? 0 : 1;
    };
    const int group = fixture.input.layerType;
    const char* rawName = group == LayerGroups::GroupTime ? "TimeRasterizer"
            : group == LayerGroups::GroupSpect ? "SpectRasterizer" : "PhaseRasterizer";
    auto& raw = fixture.repo.get<GraphicRasterizer>(rawName);
    const auto snapshot = fixture.opposite().rasterizerSnapshot();
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(event);
    bytes.writeInt(group);
    bytes.writeInt(int(chooser.valid(token)));
    bytes.writeString(candidateFile);
    bytes.writeInt(int(durable.getVerts().size()));
    bytes.writeInt(int(durable.getCubes().size()));
    bytes.writeInt(role(fixture.library.getEffectiveMesh(group)));
    bytes.writeInt(role(raw.createRenderState().mesh));
    // Primary IDs enumerate durable storage first. Candidate IDs follow it,
    // preserving every ordered corner/owner alias without address serialization.
    writeMesh(bytes, candidate, ids);
    bytes.writeInt(int(snapshot.isSampleable()));
    bytes.writeInt(snapshot.zeroIndex());
    bytes.writeInt(snapshot.oneIndex());
    bytes.writeInt(snapshot.paddingSize());
    bytes.writeInt(int(snapshot.wrapsVertices()));
    bytes.writeInt(int(snapshot.intercepts().size()));
    int candidatePairs = 0;
    for (const auto& pair : fixture.input.getInterceptPairs()) {
        candidatePairs += ids.cube(pair.parent) >= int(durable.getCubes().size());
    }
    for (const auto& intercept : snapshot.intercepts()) {
        point(bytes, { intercept.x, intercept.y });
        bytes.writeFloat(intercept.shp);
        bytes.writeInt(ids.cube(intercept.cube));
    }
    for (const auto buffer : { snapshot.waveX(), snapshot.waveY() }) {
        bytes.writeInt(buffer.size());
        for (int index = 0; index < buffer.size(); ++index) {
            bytes.writeFloat(buffer[index]);
        }
    }
    writeEvidence(bytes, name + ".preview.bin");
    std::cout << "SurfacePreview " << name << " effective=" << role(fixture.library.getEffectiveMesh(group))
              << " raw=" << role(raw.createRenderState().mesh) << " candidatePairs=" << candidatePairs
              << "/" << fixture.input.getInterceptPairs().size() << '\n';
}

std::vector<float> values(Buffer<float> buffer) {
    return buffer.empty() ? std::vector<float>() : std::vector<float>(buffer.get(), buffer.get() + buffer.size());
}

std::vector<float> positions(const std::vector<OriginalSurfaceAuthoring::Command>& commands) {
    std::vector<float> result;
    for (const auto& command : commands) {
        for (const auto position : command.positions) {
            result.push_back(position.x);
            result.push_back(position.y);
        }
    }
    return result;
}

}

TEST_CASE("Original loaded surfaces retain their actual ordinary paired paint and primary context",
          "[cycle][original-surface-authoring]") {
    for (const auto domain : { Domain::Time, Domain::Magnitude, Domain::Phase }) {
        for (const int axis : { Vertex::Time, Vertex::Red }) {
            CAPTURE(int(domain), axis);
            Fixture fixture("Cello", domain, axis);
            REQUIRE_FALSE(fixture.input.getInterceptPairs().empty());
            REQUIRE(fixture.input.getInterceptPairs().size() % 2 == 0);
            const auto event = fixture.pointer({ 0.4f, 0.4f });
            fixture.input.mouseEnter(event);
            evidence(fixture, "cello-domain" + juce::String(int(domain)) + "-axis" + juce::String(axis) + "-base");
            REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
        }
    }
}

TEST_CASE("Original saved deformations and semantic phase shift retain actual wrapped surface pairs",
          "[cycle][original-surface-authoring][wrapped]") {
    for (const int axis : { Vertex::Time, Vertex::Red }) {
        CAPTURE(axis);
        Fixture fixture("SatBass2", Domain::Time, axis);
        const auto event = fixture.pointer({ 0.4f, 0.4f });
        fixture.input.mouseEnter(event);
        const auto prefix = "satbass2-axis" + juce::String(axis);
        evidence(fixture, prefix + "-guided");
        const bool hasDensePath = std::any_of(fixture.recorder.commands.begin(), fixture.recorder.commands.end(), [](const auto& command) {
            return command.kind == Kind::Strip && command.positions.size() == Panel::linestripRes;
        });
        // This saved mesh deforms Time lines; its Red lines remain straight.
        // Guide tags alone do not select the dense LinePathPreparation branch.
        REQUIRE(hasDensePath == (axis == Vertex::Time));
        // The old phase button is absent; use its actual original semantic operation.
        fixture.repo.get<WaveformInter3D>("WaveformInter3D").doPhaseShift(0.25f);
        fixture.input.handleUpdateNowIfNeeded();
        fixture.repo.get<Updater>("Updater").update(UpdateSources::SourceMorph, Update);
        fixture.input.performUpdate(Update);
        evidence(fixture, prefix + "-shifted");
        const bool hasWrappedPairs = std::any_of(
                fixture.input.getInterceptPairs().begin(), fixture.input.getInterceptPairs().end(),
                [](const auto& pair) { return pair.isWrapped; });
        REQUIRE(hasWrappedPairs == (axis == Vertex::Time));
    }
}

TEST_CASE("Original linked surface hover and curve selection retain actual frame and visibility paint",
          "[cycle][original-surface-authoring][surface-linkage]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const std::array<std::pair<Domain, int>, 4> configurations {{
        { Domain::Time, Vertex::Time }, { Domain::Time, Vertex::Red },
        { Domain::Magnitude, Vertex::Time }, { Domain::Phase, Vertex::Time }
    }};
    for (const auto [domain, axis] : configurations) {
        CAPTURE(int(domain), axis);
        Fixture fixture("Cello", domain, axis);
        auto& settings = fixture.repo.get<Settings>("Settings");
        for (const int setting : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
            settings.getGlobalSetting(setting) = 1;
        }
        auto& curve = fixture.opposite();
        const auto snapshot = curve.rasterizerSnapshot();
        const auto prefix = "cello-domain" + juce::String(int(domain)) + "-axis" + juce::String(axis) + "-linked";
        const Vertex2 first(0.08f, 0.97f);
        const Vertex2 second(0.42f, 0.97f);
        const int left = juce::ModifierKeys::leftButtonModifier;
        const int shift = juce::ModifierKeys::shiftModifier;
        curve.mouseEnter(fixture.pointer(curve, first, 0));
        curve.mouseMove(fixture.pointer(curve, first, 0));
        auto* firstVertex = curve.state.currentVertex;
        REQUIRE(firstVertex != nullptr);
        REQUIRE_FALSE(curve.state.mouseFlags[PanelState::WithinReshapeThresh]);
        evidence(fixture, prefix + "-curve-hover-a");
        curve.mouseDown(fixture.pointer(curve, first, left));
        REQUIRE(curve.state.actionState == PanelState::ClickSelecting);
        REQUIRE(curve.getSelected().size() == 1);
        evidence(fixture, prefix + "-curve-down");
        curve.mouseUp(fixture.pointer(curve, first, 0));
        fixture.settle();
        evidence(fixture, prefix + "-curve-up");

        curve.mouseMove(fixture.pointer(curve, second, 0));
        auto* secondVertex = curve.state.currentVertex;
        REQUIRE(secondVertex != nullptr);
        REQUIRE(secondVertex != firstVertex);
        REQUIRE_FALSE(curve.state.mouseFlags[PanelState::WithinReshapeThresh]);
        evidence(fixture, prefix + "-curve-hover-b");
        curve.mouseDown(fixture.pointer(curve, second, left | shift));
        REQUIRE(curve.state.actionState == PanelState::ClickSelecting);
        REQUIRE(curve.getSelected().size() == 2);
        evidence(fixture, prefix + "-curve-shift-down");
        curve.mouseUp(fixture.pointer(curve, second, shift));
        fixture.settle();
        evidence(fixture, prefix + "-curve-shift-up");
        // The 2D press prepares only its own moving frames. Original 3D paint
        // falls back to logical selection; do not prepare extra linked frames.
        REQUIRE(fixture.input.getSelectedMovingVerts().empty());
        REQUIRE(std::any_of(fixture.recorder.commands.begin(), fixture.recorder.commands.end(), [](const auto& command) {
            return command.kind == Kind::Points && command.first == Color(0.8f, 0.f, 0.55f)
                    && command.positions.size() == 2;
        }));

        const auto pairs = fixture.input.getInterceptPairs();
        REQUIRE(pairs.size() > 2);
        const Vertex2 surfaceFirst(pairs.front());
        const Vertex2 surfaceSecond(pairs.back());
        fixture.input.mouseEnter(fixture.pointer(fixture.input, surfaceFirst, 0));
        fixture.input.mouseMove(fixture.pointer(fixture.input, surfaceFirst, 0));
        REQUIRE(fixture.input.state.currentVertex != nullptr);
        const int firstIndex = fixture.input.state.currentIcpt;
        REQUIRE(firstIndex >= 0);
        evidence(fixture, prefix + "-surface-hover-a");
        fixture.input.mouseMove(fixture.pointer(fixture.input, surfaceSecond, 0));
        REQUIRE(fixture.input.state.currentIcpt >= 0);
        REQUIRE(fixture.input.state.currentIcpt != firstIndex);
        evidence(fixture, prefix + "-surface-hover-b");
        auto* retainedVertex = fixture.input.state.currentVertex;
        fixture.input.mouseExit(fixture.pointer(fixture.input, surfaceSecond, 0));
        REQUIRE(fixture.input.state.currentVertex == retainedVertex);
        evidence(fixture, prefix + "-surface-leave");

        settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 1;
        evidence(fixture, prefix + "-hover-only-outside");
        REQUIRE(std::none_of(fixture.recorder.commands.begin(), fixture.recorder.commands.end(), [](const auto& command) {
            return command.kind == Kind::Points;
        }));
        const auto oppositeMouse = curve.state.currentMouse;
        auto* oppositeVertex = curve.state.currentVertex;
        fixture.input.mouseEnter(fixture.pointer(fixture.input, surfaceFirst, 0));
        fixture.input.mouseMove(fixture.pointer(fixture.input, surfaceFirst, 0));
        REQUIRE(curve.state.currentMouse.x == oppositeMouse.x);
        REQUIRE(curve.state.currentMouse.y == oppositeMouse.y);
        REQUIRE(curve.state.currentVertex == oppositeVertex);
        evidence(fixture, prefix + "-hover-only-inside");
        REQUIRE(std::any_of(fixture.recorder.commands.begin(), fixture.recorder.commands.end(), [](const auto& command) {
            return command.kind == Kind::Points;
        }));
        fixture.input.mouseExit(fixture.pointer(fixture.input, surfaceFirst, 0));
        evidence(fixture, prefix + "-hover-only-leave");

        settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 0;
        auto& zoom = *fixture.surface.getZoomPanel();
        const auto beforeZoom = zoom.rect;
        zoom.zoomIn(false, fixture.surface.getWidth() / 2, fixture.surface.getHeight() / 2);
        REQUIRE(zoom.rect.w < beforeZoom.w);
        evidence(fixture, prefix + "-zoom");
        const float beforePan = zoom.rect.x;
        zoom.panHorizontal(-0.1f);
        REQUIRE((zoom.rect.x != beforePan) == (domain == Domain::Time));
        evidence(fixture, prefix + "-pan");
        const auto retained = curve.rasterizerSnapshot();
        REQUIRE(&retained.intercepts() == &snapshot.intercepts());
        REQUIRE(retained.waveX().get() == snapshot.waveX().get());
        REQUIRE(retained.waveY().get() == snapshot.waveY().get());
        const auto copies = MeshOperationDiagnostics::counts();
        REQUIRE(copies.deepMeshCopies == 0);
        REQUIRE(copies.jsonWrites == 0);
        REQUIRE(copies.xmlWrites == 0);
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
    }
}

TEST_CASE("Original surface preview update revert and document load retain literal binding roles",
          "[cycle][original-surface-authoring][surface-preview]") {
    for (const auto domain : { Domain::Time, Domain::Magnitude, Domain::Phase }) {
        CAPTURE(int(domain));
        Fixture fixture("Cello", domain, Vertex::Time);
        MeshPresetCatalog<Mesh> catalog("mesh");
        const juce::File folder(juce::String(CYCLE_SOURCE_DIR) + "/content/mesh/"
                + (domain == Domain::Time ? "waveform" : "spectrum"));
        catalog.appendDirectory(folder);
        const juce::String filename = domain == Domain::Time ? "triangle.mesh" : "mids.mesh";
        const auto found = std::find_if(catalog.entries().begin(), catalog.entries().end(), [&](const auto& entry) {
            return entry.file.getFileName() == filename;
        });
        REQUIRE(found != catalog.entries().end());
        auto* candidate = found->preview.get();
        REQUIRE(candidate != nullptr);
        // Chooser must retire its borrowed candidate before catalog destruction.
        SourceMeshChooserSession chooser(fixture.repo);
        const auto target = fixture.library.currentLayerTarget(fixture.input.layerType);
        const auto token = chooser.open(target);
        REQUIRE(token != 0);
        const auto prefix = "cello-domain" + juce::String(int(domain)) + "-preview";
        previewEvidence(fixture, prefix + "-before", *candidate, filename, chooser, token, 0);
        REQUIRE(chooser.preview(token, candidate));
        previewEvidence(fixture, prefix + "-sync", *candidate, filename, chooser, token, 1);
        const auto retainedRaw = fixture.opposite().rasterizerSnapshot();
        const auto frozenX = values(retainedRaw.waveX());
        const auto frozenY = values(retainedRaw.waveY());
        const auto retainedCommands = fixture.recorder.commands;
        const auto frozenPositions = positions(retainedCommands);
        REQUIRE_FALSE(frozenX.empty());
        REQUIRE_FALSE(frozenPositions.empty());
        const auto requireRetained = [&] {
            // Retained SnapshotView numeric buffers and leaf submission records
            // own values; never dereference their former cube/vertex aliases.
            REQUIRE(values(retainedRaw.waveX()) == frozenX);
            REQUIRE(values(retainedRaw.waveY()) == frozenY);
            REQUIRE(positions(retainedCommands) == frozenPositions);
        };

        // This actual original update reads getMesh(), while the initial preview
        // callback called updateInterceptsWithMesh(candidate). Capture both.
        fixture.input.performUpdate(Update);
        previewEvidence(fixture, prefix + "-explicit-update", *candidate, filename, chooser, token, 2);
        REQUIRE(chooser.revert(chooser.leave(token)));
        previewEvidence(fixture, prefix + "-revert-sync", *candidate, filename, chooser, token, 3);
        requireRetained();
        REQUIRE(fixture.library.isLayerTarget(target));
        REQUIRE(chooser.preview(token, candidate));
        previewEvidence(fixture, prefix + "-load-preview", *candidate, filename, chooser, token, 4);
        // Normal document loading: no private suppression, source rebinding,
        // noise reseeding, or primary/width substitute is inserted around it.
        REQUIRE(fixture.repo.get<Document>("Document").open(
                juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc"));
        previewEvidence(fixture, prefix + "-load-sync", *candidate, filename, chooser, token, 5);
        fixture.repo.get<Updater>("Updater").handleUpdateNowIfNeeded();
        fixture.settle();
        previewEvidence(fixture, prefix + "-load-ui", *candidate, filename, chooser, token, 6);
        REQUIRE_FALSE(chooser.valid(token));
        REQUIRE_FALSE(fixture.library.isLayerTarget(target));
        requireRetained();
        chooser.cancel(token);
        catalog.clear();
        requireRetained();
    }
}
