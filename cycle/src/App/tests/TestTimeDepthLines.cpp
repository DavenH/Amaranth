#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <App/tests/Support/CycleTestHarness.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/PathRepo.h>
#include <UI/Panels/GLPanelRenderer.h>
#include <UI/VertexPanels/Waveform2D.h>
#include <UI/VisualDsp.h>
#include <Util/CycleEnums.h>

#include <App/CycleLayerGroups.h>
#include <App/CycleMorphDocument.h>
#include <App/CycleMeshLibraryConfig.h>
#include <App/EnvelopeEditorState.h>
#include <App/GraphicProductsSource.h>
#include <App/TimeGraphicSource.h>
#include <Curve/Rasterization/Rasterizer/GraphicRasterizer.h>
#include <Inter/WaveformInter2D.h>

#include "Support/OriginalTimeDepthLines.h"

namespace {

constexpr int group = LayerGroups::GroupTime;
constexpr int width = 40;

// This recorder calls the actual old Panel2D/Panel preparation. It contains no
// guide, Scratch, interpolation, color or projection recipe of its own.
class DepthRecorder final : public GLPanelRenderer {
public:
    using Kind = OriginalTimeDepthLines::Kind;
    using Command = OriginalTimeDepthLines::Command;

    DepthRecorder() : GLPanelRenderer(nullptr) {
    }

    void setCurrentColour(const Color& value) override { colour = value; }
    void setCurrentColour(float r, float g, float b) override { colour = Color(r, g, b); }
    void setCurrentColour(float r, float g, float b, float a) override { colour = Color(r, g, b, a); }
    void setCurrentLineWidth(float value) override { lineWidth = value; }

    void drawLine(float x1, float y1, float x2, float y2, bool scale) override {
        commands.push_back({ Kind::Line, scale, lineWidth, colour, colour, { { x1, y1 }, { x2, y2 } } });
    }

    void drawLine(float x1, float y1, float x2, float y2, const Color& first, const Color& last) override {
        commands.push_back({ Kind::Gradient, false, lineWidth, first, last, { { x1, y1 }, { x2, y2 } } });
    }

    void drawLineStrip(BufferXY& positions, bool scale) override {
        Command command { Kind::Strip, scale, lineWidth, colour, colour, {} };
        command.positions.reserve(static_cast<std::size_t>(positions.size()));
        for (int index = 0; index < positions.size(); ++index) {
            command.positions.emplace_back(positions.x[index], positions.y[index]);
        }
        commands.push_back(std::move(command));
    }

    void drawPoint(float size, Vertex2 position, bool scale) override {
        commands.push_back({ Kind::Point, scale, size, colour, colour, { position } });
    }

    std::size_t count(Kind kind) const {
        return static_cast<std::size_t>(std::count_if(commands.begin(), commands.end(), [kind](const auto& command) {
            return command.kind == kind;
        }));
    }

    std::vector<Command> commands;
    Color colour;
    float lineWidth {};
};

struct RawUpdates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        if (type == Update) {
            ++updates;
        }
    }
    std::size_t updates {};
};

struct Fixture {
    explicit Fixture(const char* preset) :
            repo       (harness.getRepo())
        ,   panel      (repo.get<Waveform2D>("Waveform2D"))
        ,   interactor (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   visual     (repo.get<VisualDsp>("VisualDsp"))
        ,   guides     (repo.get<GuideCurveRuntime>("GuideCurveRuntime"))
        ,   morph      (repo.get<CycleMorphDocument>("CycleMorphDocument"))
        ,   products   (repo)
        ,   source     (repo) {
        CycleMeshLibraryConfig::configure(library);
        REQUIRE(library.getGroupBindings().scratch == LayerGroups::GroupScratch);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + preset + ".cyc"));
            library.setCurrentIndex(group, 0);
            repo.get<Settings>("Settings").getGlobalSetting(AppSettings::DrawWave) = 0;
            repo.get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            morph.setPrimaryDimension(Vertex::Time);
            repo.get<TimeRasterizer>("TimeRasterizer").setNoiseSeed(713);
            prepare();
        }
        auto* canvas = panel.getComponent();
        REQUIRE(canvas != nullptr);
        canvas->setSize(600, 260);
        panel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
        previous = panel.getPanelRenderer();
        panel.setPanelRenderer(&recorder);
        repo.get<TimeRasterizer>("TimeRasterizer").addListener(&raw);
        repo.get<EditWatcher>("EditWatcher").reset();
    }

    ~Fixture() {
        panel.setPanelRenderer(previous);
    }

    void prepare() {
        const auto publication = products.prepare(width);
        REQUIRE(publication.status == GraphicProductsSource::Status::Ready);
        REQUIRE(source.prepareCrossSection().status == TimeGraphicSource::Status::Ready);
        interactor.performUpdate(Update);
    }

    std::vector<DepthRecorder::Command> capture() {
        const auto rawUpdates = raw.updates;
        const auto singles = guides.preparationCount();
        const auto bulk = guides.waveformPreparationCount();
        const auto canonical = products.counts();
        const auto before = MeshOperationDiagnostics::counts();
        const auto snapshot = interactor.rasterizerSnapshot();
        recorder.commands.clear();
        {
            const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
            const juce::ScopedLock calculation(visual.getCalculationLock());
            const GuideCurveProvider::ScopedAccess access(&guides);
            panel.drawDepthLinesAndVerts();
        }
        REQUIRE(raw.updates == rawUpdates);
        REQUIRE(guides.preparationCount() == singles);
        REQUIRE(guides.waveformPreparationCount() == bulk);
        REQUIRE(products.counts().envelopeGrids == canonical.envelopeGrids);
        REQUIRE(products.counts().stages == canonical.stages);
        const auto afterSnapshot = interactor.rasterizerSnapshot();
        REQUIRE(&afterSnapshot.intercepts() == &snapshot.intercepts());
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.vertexCopies == before.vertexCopies);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
        return recorder.commands;
    }

    // The recorder and Updateable observer outlive repository teardown. The
    // original renderer is restored explicitly before either can be destroyed.
    DepthRecorder recorder;
    RawUpdates raw;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    Waveform2D& panel;
    WaveformInter2D& interactor;
    MeshLibrary& library;
    VisualDsp& visual;
    GuideCurveRuntime& guides;
    CycleMorphDocument& morph;
    GraphicProductsSource products;
    TimeGraphicSource source;
    PanelRenderer* previous {};
};

std::vector<std::uint32_t> payload(const std::vector<DepthRecorder::Command>& commands) {
    std::vector<std::uint32_t> result { 1, static_cast<std::uint32_t>(commands.size()) };
    const auto scalar = [&](float value) {
        std::uint32_t bits {};
        std::memcpy(&bits, &value, sizeof(bits));
        result.push_back(bits);
    };
    for (const auto& command : commands) {
        result.push_back(static_cast<std::uint32_t>(command.kind));
        result.push_back(command.scale ? 1u : 0u);
        scalar(command.width);
        for (const auto& colour : { command.first, command.last }) {
            for (int channel = 0; channel < 4; ++channel) {
                scalar(colour.v[channel]);
            }
        }
        result.push_back(static_cast<std::uint32_t>(command.positions.size()));
        for (const auto& position : command.positions) {
            scalar(position.x);
            scalar(position.y);
        }
    }
    return result;
}

void evidence(Fixture& fixture, const char* name, const std::vector<DepthRecorder::Command>& commands) {
    if (const auto original = OriginalTimeDepthLines::read(name)) {
        OriginalTimeDepthLines::requireEqual(commands, OriginalTimeDepthLines::projected(
                *original, fixture.panel.getViewportBounds(), fixture.panel.getZoomPanel()->rect));
    }
    const auto words = payload(commands);
    juce::MemoryOutputStream bytes;
    for (auto word : words) {
        bytes.writeInt(static_cast<int>(word));
    }
    const auto digest = juce::SHA256(bytes.getData(), bytes.getDataSize()).toHexString();
    std::cout << "OriginalTimeDepthLines trace=" << name << " commands=" << commands.size()
              << " strips=" << fixture.recorder.count(DepthRecorder::Kind::Strip)
              << " gradients=" << fixture.recorder.count(DepthRecorder::Kind::Gradient)
              << " connectors=" << fixture.recorder.count(DepthRecorder::Kind::Line)
              << " endpoints=" << fixture.recorder.count(DepthRecorder::Kind::Point)
              << " words=" << words.size() << " sha256=" << digest << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DEPTH_EVIDENCE_DIR", {});
    if (directory.isEmpty()) {
        return;
    }
    const juce::File folder(directory);
    REQUIRE(folder.createDirectory().wasOk());
    REQUIRE(folder.getChildFile(juce::String(name) + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    juce::String metadata;
    metadata << "trace=" << name << "\nsha256=" << digest << "\nseed=713\nviewport=600x260\nzoom=0,0,1,1\n"
             << "primary=" << fixture.morph.getPrimaryDimension() << "\ntime=" << fixture.morph.getValue(Vertex::Time)
             << "\nred=" << fixture.morph.getValue(Vertex::Red) << "\nblue=" << fixture.morph.getValue(Vertex::Blue)
             << "\nstage=" << fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::ViewStage)
             << "\nscratchChannel=" << fixture.library.getCurrentProps(group)->scratchChan
             << "\nscratchGroup=" << fixture.library.getGroupBindings().scratch
             << "\nspeedApplicable=" << int(fixture.panel.isSpeedApplicable()) << '\n';
    REQUIRE(folder.getChildFile(juce::String(name) + ".txt").replaceWithText(metadata));
}

void diagnosticFacts(Fixture& fixture, const char* name) {
    const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculation(fixture.visual.getCalculationLock());
    auto& paths = fixture.repo.get<PathRepo>("PathRepo");
    const int channel = fixture.panel.getLayerScratchChannel();
    const int scratchGroup = fixture.library.getGroupBindings().scratch;
    const auto* properties = scratchGroup >= 0 && channel >= 0
            && channel < fixture.library.getLayerGroup(scratchGroup).size()
            ? fixture.library.getProps(scratchGroup, channel) : nullptr;
    const juce::ScopedLock envelope(fixture.visual.getEnvelopeLock());
    const juce::ScopedLock pathLock(paths.getLock());
    const auto c1 = paths.getScratchContext(channel).panelBuffer;
    const auto visual = fixture.visual.getScratchContext(channel).panelBuffer;
    std::cout << "OriginalTimeDepthFacts trace=" << name << " speedApplicable=" << fixture.panel.isSpeedApplicable()
              << " scratchApplicable=" << fixture.panel.isScratchApplicable()
              << " stage=" << fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::ViewStage)
              << " channel=" << channel << " scratchGroup=" << scratchGroup
              << " active=" << (properties != nullptr && properties->active)
              << " samePanelBuffer=" << (c1.get() == visual.get())
              << " pathSize=" << c1.size() << " visualSize=" << visual.size() << '\n';
}

void requireCommands(Fixture& fixture, const std::vector<DepthRecorder::Command>& commands) {
    REQUIRE_FALSE(commands.empty());
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    const auto points = snapshot.colorPoints().size();
    const auto strips = fixture.recorder.count(DepthRecorder::Kind::Strip);
    const auto gradients = fixture.recorder.count(DepthRecorder::Kind::Gradient);
    const auto connectors = fixture.recorder.count(DepthRecorder::Kind::Line);
    REQUIRE(strips > 0);
    REQUIRE(gradients > 0);
    REQUIRE((gradients % 2) == 0);
    REQUIRE(strips + gradients / 2 == points);
    REQUIRE(connectors == 2 * strips);
    REQUIRE(fixture.recorder.count(DepthRecorder::Kind::Point) == 2 * points);
    bool endpoints = false;
    for (const auto& command : commands) {
        if (command.kind == DepthRecorder::Kind::Point) {
            endpoints = true;
            REQUIRE_FALSE(command.scale);
            REQUIRE(command.positions.size() == 1);
            REQUIRE(command.width > 0.f);
        } else {
            REQUIRE_FALSE(endpoints);
            REQUIRE(command.width == 1.f);
            if (command.kind == DepthRecorder::Kind::Strip) {
                REQUIRE_FALSE(command.scale);
                REQUIRE(command.positions.size() == 256);
            } else {
                REQUIRE(command.positions.size() == 2);
                REQUIRE_FALSE(command.scale);
            }
        }
    }
}

}

TEST_CASE("Original Time depth submissions retain real ordinary guided paths connectors and endpoint order",
          "[cycle][time-depth-lines][original-time-depth]") {
    for (const auto* preset : { "Cello", "SatBass2" }) {
        CAPTURE(preset);
        Fixture fixture(preset);
        diagnosticFacts(fixture, preset);
        const auto commands = fixture.capture();
        requireCommands(fixture, commands);
        evidence(fixture, preset, commands);
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
    }
}

TEST_CASE("Original Time depth paths consume selected Scratch independently of a non-Time primary raw curve",
          "[cycle][time-depth-lines][original-time-depth][scratch]") {
    Fixture fixture("SatBass2");
    {
        CycleTestSupport::ScopedPresetLoadSuppression suppression(fixture.repo);
        REQUIRE(fixture.morph.setPrimaryDimension(Vertex::Red));
        fixture.prepare();
    }
    REQUIRE(fixture.library.getCurrentProps(group)->scratchChan == 0);
    REQUIRE(fixture.library.getGroupBindings().scratch == LayerGroups::GroupScratch);
    REQUIRE(fixture.library.getProps(LayerGroups::GroupScratch, 0)->active);
    diagnosticFacts(fixture, "SatBass2-red-scratch-active");
    const auto active = fixture.capture();
    requireCommands(fixture, active);
    evidence(fixture, "SatBass2-red-scratch-active", active);
    const auto rawSnapshot = fixture.interactor.rasterizerSnapshot();
    const auto rawUpdates = fixture.raw.updates;
    const auto before = fixture.products.counts();
    {
        CycleTestSupport::ScopedPresetLoadSuppression suppression(fixture.repo);
        EnvelopeEditorState envelopes(fixture.repo);
        envelopes.selectGroup(LayerGroups::GroupScratch);
        fixture.library.setCurrentIndex(LayerGroups::GroupScratch, 0);
        REQUIRE(envelopes.toggleEnabled());
        REQUIRE(fixture.products.prepareEnvelope(width, LayerGroups::GroupScratch).status == GraphicProductsSource::Status::Ready);
    }
    REQUIRE_FALSE(fixture.library.getProps(LayerGroups::GroupScratch, 0)->active);
    diagnosticFacts(fixture, "SatBass2-red-scratch-disabled");
    REQUIRE(fixture.raw.updates == rawUpdates);
    const auto afterSnapshot = fixture.interactor.rasterizerSnapshot();
    REQUIRE(&afterSnapshot.intercepts() == &rawSnapshot.intercepts());
    const auto disabled = fixture.capture();
    requireCommands(fixture, disabled);
    evidence(fixture, "SatBass2-red-scratch-disabled", disabled);
    REQUIRE(payload(disabled) != payload(active));
    REQUIRE(fixture.products.counts().stages[VisualDsp::TimeStage] == before.stages[VisualDsp::TimeStage] + 1);
}
