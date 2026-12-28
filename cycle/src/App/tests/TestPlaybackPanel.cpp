#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/Effects/Equalizer.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>

#include "Support/CycleTestHarness.h"
#include "../CycleEffectsDocument.h"
#include "../CycleMeshLibraryConfig.h"
#include "../FileManager.h"
#include "../CycleTour.h"
#include "../GraphicProductsSource.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../UI/Panels/GeneralControls.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/PlaybackPanel.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/Widgets/MidiKeyboard.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct PlayButton {
    using Type = TwoStateButton GeneralControls::*;
    friend Type member(PlayButton);
};

struct RewindButton {
    using Type = IconButton GeneralControls::*;
    friend Type member(RewindButton);
};

struct EndButton {
    using Type = IconButton GeneralControls::*;
    friend Type member(EndButton);
};

struct Transport {
    using Type = CycleTransport PlaybackPanel::*;
    friend Type member(Transport);
};

template struct PrivateRead<PlayButton, &GeneralControls::play>;
template struct PrivateRead<RewindButton, &GeneralControls::rewind>;
template struct PrivateRead<EndButton, &GeneralControls::ffwd>;
template struct PrivateRead<Transport, &PlaybackPanel::transport>;

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override { count += type == Update; }
    std::uint64_t count {};
};

struct Notes final : juce::MidiKeyboardState::Listener {
    struct Event {
        bool on;
        int channel;
        int key;
        float velocity;
    };

    void handleNoteOn(juce::MidiKeyboardState*, int channel, int key, float velocity) override {
        events.push_back({ true, channel, key, velocity });
    }
    void handleNoteOff(juce::MidiKeyboardState*, int channel, int key, float velocity) override {
        events.push_back({ false, channel, key, velocity });
    }

    std::vector<Event> events;
};

struct Fixture {
    explicit Fixture(bool alignProgress = true, const char* preset = "Cello.cyc") :
            repo     (harness.getRepo())
        ,   playback (repo.get<PlaybackPanel>("PlaybackPanel"))
        ,   morph    (repo.get<MorphPanel>("MorphPanel"))
        ,   controls (repo.get<GeneralControls>("GeneralControls"))
        ,   waveform (repo.get<Waveform3D>("Waveform3D")) {
        CycleMeshLibraryConfig::configure(repo.get<MeshLibrary>("MeshLibrary"));
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + preset));
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
            repo.get<MeshLibrary>("MeshLibrary").setCurrentIndex(LayerGroups::GroupTime, 0);
            repo.get<MeshLibrary>("MeshLibrary").setCurrentIndex(LayerGroups::GroupSpect, 0);
            waveform.Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
            repo.get<Waveform2D>("Waveform2D").Panel::getComponent()->setSize(600, 260);
            repo.get<Envelope2D>("Envelope2D").Panel::getComponent()->setSize(600, 260);
            playback.setSize(128, 24);
            waveform.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            repo.get<Spectrum3D>("Spectrum3D").getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            auto& envelope = repo.get<EnvelopeInter2D>("EnvelopeInter2D");
            envelope.switchedEnvelope(LayerGroups::GroupVolume, false, true);
            envelope.getEnvRasterizer()->setNoiseSeed(713);
            REQUIRE(GraphicProductsSource(repo).prepare(waveform.getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            const auto prepared = envelope.getGraphicSource().prepareCrossSection(
                    repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 });
            REQUIRE(prepared.status == EnvelopeGraphicSource::Status::Ready);
            if (alignProgress) {
                playback.setProgress(morph.getValue(Vertex::Time));
            }
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        const auto rasterizers = raw();
        for (std::size_t index = 0; index < rasterizers.size(); ++index) {
            rasterizers[index]->addListener(&updates[index]);
        }
        repo.get<AudioHub>("AudioHub").getKeyboardState().addListener(&notes);
        MeshOperationDiagnostics::reset();
    }

    ~Fixture() {
        playback.stopPlayback();
        playback.stopTimer(PlaybackPanel::ReleaseTimerId);
        repo.get<AudioHub>("AudioHub").getKeyboardState().removeListener(&notes);
    }

    std::array<GraphicRasterizer*, 3> raw() {
        return { &repo.get<TimeRasterizer>("TimeRasterizer"),
                 &repo.get<SpectRasterizer>("SpectRasterizer"),
                 &repo.get<PhaseRasterizer>("PhaseRasterizer") };
    }

    juce::Point<int> pixel(float x) const {
        return { 64 + juce::roundToInt(waveform.sx(x)), 12 };
    }

    juce::MouseEvent pointer(juce::Point<int> point, int button,
                             juce::Point<int> start = {}) {
        return { juce::Desktop::getInstance().getMainMouseSource(), point.toFloat(),
                 juce::ModifierKeys(button), 1.f, 0.f, 0.f, 0.f, 0.f,
                 &playback, &playback, juce::Time(1), start.toFloat(), juce::Time(1),
                 1, button != 0 && point != start };
    }

    void primary(int axis) { repo.get<MainPanel>("MainPanel").setPrimaryDimension(axis, false); }
    void play() { controls.buttonClicked(&(controls.*member(PlayButton {}))); }
    void rewind() { controls.buttonClicked(&(controls.*member(RewindButton {}))); }
    void end() { controls.buttonClicked(&(controls.*member(EndButton {}))); }
    bool stoppedIcon() const { return (controls.*member(PlayButton {})).isFirstState(); }

    // Updateable has no listener removal; these observers outlive the repository.
    std::array<Updates, 3> updates;
    Notes notes;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    PlaybackPanel& playback;
    MorphPanel& morph;
    GeneralControls& controls;
    Waveform3D& waveform;
};

void writeSnapshot(juce::MemoryOutputStream& bytes, const Rasterization::SnapshotView& snapshot) {
    for (const int value : { int(snapshot.isSampleable()), snapshot.zeroIndex(), snapshot.oneIndex(),
                             snapshot.paddingSize(), int(snapshot.wrapsVertices()) }) {
        bytes.writeInt(value);
    }
    for (const auto buffer : { snapshot.waveX(), snapshot.waveY() }) {
        bytes.writeInt(buffer.size());
        for (int index = 0; index < buffer.size(); ++index) {
            bytes.writeFloat(buffer[index]);
        }
    }
    bytes.writeInt(int(snapshot.intercepts().size()));
    for (const auto& intercept : snapshot.intercepts()) {
        bytes.writeFloat(intercept.x);
        bytes.writeFloat(intercept.y);
        bytes.writeFloat(intercept.shp);
    }
}

void writeStable(juce::MemoryOutputStream& bytes, Fixture& fixture) {
    bytes.writeInt(1);
    auto& settings = fixture.repo.get<Settings>("Settings");
    for (const int value : { settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis),
            settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup),
            settings.getGlobalSettingValue(AppSettings::DrawWave),
            settings.getGlobalSettingValue(AppSettings::WaveLoaded), int(fixture.playback.isPlaying()),
            int(fixture.stoppedIcon()), int(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId)),
            int(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId)),
            fixture.repo.get<MidiKeyboard>("MidiKeyboard").getAuditionKey() }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(int(fixture.notes.events.size()));
    for (const auto event : fixture.notes.events) {
        bytes.writeInt(int(event.on));
        bytes.writeInt(event.channel);
        bytes.writeInt(event.key);
        bytes.writeFloat(event.velocity);
    }
}

void writeNumeric(juce::MemoryOutputStream& bytes, Fixture& fixture) {
    writeStable(bytes, fixture);
    bytes.writeFloat(fixture.playback.getProgress());
    bytes.writeDouble(fixture.playback.getEnvelopePos());
    const auto morph = fixture.morph.getMorphPosition();
    for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        bytes.writeFloat(morph[axis].getCurrentValue());
        bytes.writeFloat(morph[axis].getTargetValue());
        bytes.writeFloat(morph.depthAt(axis));
    }
    for (auto* zoom : { fixture.waveform.getZoomPanel(),
            fixture.repo.get<Spectrum3D>("Spectrum3D").getZoomPanel(),
            fixture.repo.get<Envelope2D>("Envelope2D").getZoomPanel() }) {
        const auto rect = zoom->getZoomRect();
        for (const float value : { rect.x, rect.y, rect.w, rect.h }) {
            bytes.writeFloat(value);
        }
    }
    const auto rasterizers = fixture.raw();
    for (std::size_t index = 0; index < rasterizers.size(); ++index) {
        bytes.writeInt(rasterizers[index]->getNoiseSeed());
        bytes.writeInt64(juce::int64(fixture.updates[index].count));
        const auto position = rasterizers[index]->getMorphPosition();
        for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat(position[axis].getCurrentValue());
            bytes.writeFloat(position[axis].getTargetValue());
            bytes.writeFloat(position.depthAt(axis));
        }
        writeSnapshot(bytes, rasterizers[index]->snapshotView());
    }
    auto* envelope = fixture.repo.get<EnvelopeInter2D>("EnvelopeInter2D").getEnvRasterizer();
    REQUIRE(envelope != nullptr);
    int loop = -1;
    int sustain = -1;
    envelope->getIndices(loop, sustain);
    bytes.writeInt(loop);
    bytes.writeInt(sustain);
    writeSnapshot(bytes, envelope->snapshotView());
    bytes.writeFloat(fixture.playback.getScratchPosition(0));
    const auto copies = MeshOperationDiagnostics::counts();
    for (const auto count : { copies.vertexCopies, copies.ownerEntriesCopied, copies.deepMeshCopies,
                              copies.jsonWrites, copies.xmlWrites }) {
        bytes.writeInt64(juce::int64(count));
    }
    bytes.writeInt(fixture.playback.getWidth());
    bytes.writeInt(fixture.playback.getHeight());
    const auto viewport = fixture.waveform.getViewportBounds();
    for (const float value : { float(viewport.width), float(viewport.height), float(viewport.paddingLeft),
                              float(viewport.paddingRight), float(viewport.verticalPadding) }) {
        bytes.writeFloat(value);
    }
    bytes.writeInt(fixture.playback.getNumChildComponents());
    for (auto* child : fixture.playback.getChildren()) {
        const auto bounds = child->getBounds();
        for (const int value : { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() }) {
            bytes.writeInt(value);
        }
    }
    juce::Image image(juce::Image::ARGB, fixture.playback.getWidth(), fixture.playback.getHeight(), true);
    juce::Graphics graphics(image);
    fixture.playback.paint(graphics);
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            bytes.writeInt(int(image.getPixelAt(x, y).getARGB()));
        }
    }
}

enum class ReferenceDifference { None, RetiredReleaseOnRestart };

void evidence(Fixture& fixture, const juce::String& name, bool clockDependent = false,
              ReferenceDifference difference = ReferenceDifference::None) {
    INFO(name);
    juce::MemoryOutputStream compared;
    if (clockDependent) {
        writeStable(compared, fixture);
    } else {
        writeNumeric(compared, fixture);
    }
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_PLAYBACK_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == compared.getDataSize());
        if (difference == ReferenceDifference::RetiredReleaseOnRestart) {
            // Version 1 has Release's stable flag at byte 32. Pin the one
            // intentional correction; every other original byte remains exact.
            constexpr std::size_t releaseOffset = 8 * sizeof(std::int32_t);
            constexpr std::size_t afterRelease = releaseOffset + sizeof(std::int32_t);
            REQUIRE(expected.getSize() >= afterRelease);
            juce::MemoryInputStream original(expected, false);
            juce::MemoryInputStream current(compared.getData(), compared.getDataSize(), false);
            REQUIRE(original.readInt() == 1);
            REQUIRE(current.readInt() == 1);
            REQUIRE(original.setPosition(releaseOffset));
            REQUIRE(current.setPosition(releaseOffset));
            REQUIRE(original.readInt() == 1);
            REQUIRE(current.readInt() == 0);
            REQUIRE(std::memcmp(expected.getData(), compared.getData(), releaseOffset) == 0);
            REQUIRE(std::memcmp(static_cast<const char*>(expected.getData()) + afterRelease,
                                static_cast<const char*>(compared.getData()) + afterRelease,
                                expected.getSize() - afterRelease) == 0);
        } else {
            REQUIRE(std::memcmp(expected.getData(), compared.getData(), expected.getSize()) == 0);
        }
    }
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_PLAYBACK_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(compared.getData(), compared.getDataSize()));
        if (clockDependent) {
            juce::MemoryOutputStream numeric;
            writeNumeric(numeric, fixture);
            REQUIRE(folder.getChildFile(name + ".clock.bin").replaceWithData(numeric.getData(), numeric.getDataSize()));
        }
    }
    std::cout << "PlaybackOriginal " << name << " x=" << fixture.playback.getProgress()
              << " env=" << fixture.playback.getEnvelopePos() << " playing=" << fixture.playback.isPlaying()
              << " notes=" << fixture.notes.events.size() << " bytes=" << compared.getDataSize()
              << " exactNumeric=" << !clockDependent << '\n';
}

}

TEST_CASE("Original Playback scrubs the actual primary, depth, zoom and transport endpoints",
          "[cycle][original-playback][playback-nonclock]") {
    for (const int axis : { Vertex::Time, Vertex::Red }) {
        DYNAMIC_SECTION("primary=" << axis) {
            Fixture fixture;
            fixture.primary(axis);
            const auto prefix = "playback-primary" + juce::String(axis) + "-";
            evidence(fixture, prefix + "before");
            auto start = fixture.pixel(0.23f);
            fixture.playback.mouseDown(fixture.pointer(start, juce::ModifierKeys::leftButtonModifier, start));
            evidence(fixture, prefix + "left-down");
            for (const float position : { 0.46f, 0.71f }) {
                fixture.playback.mouseDrag(fixture.pointer(fixture.pixel(position), juce::ModifierKeys::leftButtonModifier, start));
                REQUIRE(fixture.morph.getValue(axis) == fixture.playback.getProgress());
                evidence(fixture, prefix + "left-move" + juce::String(position < 0.5f ? 1 : 2));
            }
            fixture.playback.mouseUp(fixture.pointer(fixture.pixel(0.71f), 0, start));
            evidence(fixture, prefix + "left-up");
            fixture.playback.mouseDown(fixture.pointer({ -100, 12 }, juce::ModifierKeys::leftButtonModifier));
            REQUIRE(fixture.playback.getProgress() == 0.f);
            evidence(fixture, prefix + "left-low");
            fixture.playback.mouseDrag(fixture.pointer({ 500, 12 }, juce::ModifierKeys::leftButtonModifier));
            REQUIRE(fixture.playback.getProgress() == 1.f);
            evidence(fixture, prefix + "left-high");
            fixture.playback.setProgress(0.25f, false);
            evidence(fixture, prefix + "set-progress-no-initial-slider");
            start = fixture.pixel(0.93f);
            fixture.playback.mouseDown(fixture.pointer(start, juce::ModifierKeys::rightButtonModifier, start));
            evidence(fixture, prefix + "depth-down");
            fixture.playback.mouseDrag(fixture.pointer(fixture.pixel(0.67f), juce::ModifierKeys::rightButtonModifier, start));
            evidence(fixture, prefix + "depth-move1");
            fixture.playback.mouseDrag(fixture.pointer(fixture.pixel(0.12f), juce::ModifierKeys::rightButtonModifier, start));
            REQUIRE(fixture.morph.getDepth(axis) == 0.f);
            evidence(fixture, prefix + "depth-move2-clamp");
            fixture.playback.mouseUp(fixture.pointer(fixture.pixel(0.12f), 0, start));
            fixture.morph.setViewDepth(axis, 0.4f);
            fixture.playback.mouseDown(fixture.pointer(fixture.pixel(0.8f), juce::ModifierKeys::middleButtonModifier));
            REQUIRE(fixture.morph.getDepth(axis) == 0.f);
            evidence(fixture, prefix + "middle-clear");
            fixture.morph.setViewDepth(axis, 0.5f);
            auto* attack = dynamic_cast<juce::Button*>(fixture.playback.getComponent(CycleTour::TargPlaybackZoomAttack));
            REQUIRE(attack != nullptr);
            fixture.playback.buttonClicked(attack);
            REQUIRE(fixture.playback.getProgress() == 0.f);
            REQUIRE(fixture.morph.getDepth(axis) == 0.1f);
            evidence(fixture, prefix + "zoom-attack");
            auto* full = dynamic_cast<juce::Button*>(fixture.playback.getComponent(CycleTour::TargPlaybackZoomFull));
            REQUIRE(full != nullptr);
            fixture.playback.buttonClicked(full);
            REQUIRE(fixture.morph.getDepth(axis) == 1.f);
            evidence(fixture, prefix + "zoom-full");
            fixture.end();
            REQUIRE(fixture.playback.getProgress() == 1.f);
            evidence(fixture, prefix + "end");
            fixture.rewind();
            REQUIRE(fixture.playback.getProgress() == 0.f);
            REQUIRE_FALSE(fixture.playback.isPlaying());
            REQUIRE(fixture.stoppedIcon());
            evidence(fixture, prefix + "rewind");
        }
    }
}

TEST_CASE("Original Playback Play and Stop route actual audition notes and toolbar state",
          "[cycle][original-playback][playback-clock-qualified]") {
    Fixture fixture;
    fixture.primary(Vertex::Time);
    fixture.repo.get<MidiKeyboard>("MidiKeyboard").setAuditionKey(67);
    fixture.playback.setProgress(0.42f);
    evidence(fixture, "playback-controls-before");
    fixture.play();
    REQUIRE(fixture.playback.isPlaying());
    REQUIRE_FALSE(fixture.stoppedIcon());
    REQUIRE(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId));
    REQUIRE(fixture.notes.events.size() == 1);
    REQUIRE(fixture.notes.events.back().on);
    REQUIRE(fixture.notes.events.back().channel == 1);
    REQUIRE(fixture.notes.events.back().key == 67);
    REQUIRE(fixture.notes.events.back().velocity == 0.8f);
    evidence(fixture, "playback-controls-play", true);
    fixture.play();
    REQUIRE_FALSE(fixture.playback.isPlaying());
    REQUIRE(fixture.stoppedIcon());
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId));
    REQUIRE(fixture.playback.getProgress() == 0.f);
    REQUIRE(fixture.notes.events.size() == 2);
    REQUIRE_FALSE(fixture.notes.events.back().on);
    REQUIRE(fixture.notes.events.back().key == 67);
    evidence(fixture, "playback-controls-stop-rewind", true);
    fixture.end();
    REQUIRE(fixture.playback.getProgress() == 1.f);
    REQUIRE(fixture.playback.startPlayback());
    REQUIRE(fixture.playback.isPlaying());
    REQUIRE(fixture.playback.getProgress() < 1.f);
    REQUIRE(fixture.notes.events.size() == 3);
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId));
    evidence(fixture, "playback-direct-start-from-end", true, ReferenceDifference::RetiredReleaseOnRestart);
    const float progress = fixture.playback.getProgress();
    fixture.playback.stopPlayback();
    REQUIRE(fixture.playback.getProgress() == progress);
    REQUIRE(fixture.notes.events.size() == 4);
    REQUIRE_FALSE(fixture.notes.events.back().on);
    REQUIRE(fixture.stoppedIcon());
    evidence(fixture, "playback-direct-stop-retains-position", true);
}

TEST_CASE("Shared Playback elapsed input preserves actual publication, note and timer ownership",
          "[cycle][playback-elapsed][playback-transport]") {
    Fixture fixture;
    fixture.primary(Vertex::Time);
    fixture.repo.get<MidiKeyboard>("MidiKeyboard").setAuditionKey(67);
    auto& transport = fixture.playback.*member(Transport {});
    const float duration = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getVoiceLengthSeconds();
    REQUIRE(duration > 0.f);
    REQUIRE(fixture.playback.startPlayback());
    fixture.playback.setProgress(0.f);
    const auto retained = fixture.raw()[0]->snapshotView();
    std::vector<float> retainedValues;
    for (int index = 0; index < retained.waveY().size(); ++index) {
        retainedValues.push_back(retained.waveY()[index]);
    }
    const auto initialSeed = fixture.raw()[0]->getNoiseSeed();
    MeshOperationDiagnostics::reset();
    transport.tick(CycleTransport::Timer::Main, duration * 0.2f);
    REQUIRE(fixture.playback.getProgress() == Catch::Approx(0.2f));
    REQUIRE(fixture.morph.getValue(Vertex::Time) == fixture.playback.getProgress());
    const auto firstSeed = fixture.raw()[0]->getNoiseSeed();
    REQUIRE(firstSeed != initialSeed);
    transport.tick(CycleTransport::Timer::Main, duration * 0.3f);
    REQUIRE(fixture.playback.getProgress() == Catch::Approx(0.5f));
    REQUIRE(fixture.morph.getValue(Vertex::Time) == fixture.playback.getProgress());
    REQUIRE(fixture.raw()[0]->getNoiseSeed() != firstSeed);
    for (int index = 0; index < retained.waveY().size(); ++index) {
        REQUIRE(retained.waveY()[index] == retainedValues[std::size_t(index)]);
    }
    REQUIRE(fixture.notes.events.size() == 1);
    fixture.playback.stopPlayback();
    REQUIRE(fixture.notes.events.size() == 2);
    REQUIRE_FALSE(fixture.notes.events.back().on);
    REQUIRE(transport.isTimerRunning(CycleTransport::Timer::Release));
    REQUIRE(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId));
    REQUIRE(fixture.playback.startPlayback());
    REQUIRE(transport.isTimerRunning(CycleTransport::Timer::Main));
    REQUIRE(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId));
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId));
    fixture.playback.stopPlayback();
    transport.tick(CycleTransport::Timer::Release, duration * 10.f);
    REQUIRE_FALSE(transport.isTimerRunning(CycleTransport::Timer::Release));
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId));
    REQUIRE(fixture.notes.events.size() == 4);
    REQUIRE(fixture.playback.startPlayback());
    fixture.playback.setProgress(0.9f);
    transport.tick(CycleTransport::Timer::Main, duration * 0.2f);
    REQUIRE(fixture.playback.getProgress() == 1.f);
    REQUIRE_FALSE(fixture.playback.isPlaying());
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId));
    REQUIRE(fixture.notes.events.size() == 6);
    REQUIRE_FALSE(fixture.notes.events.back().on);
    fixture.rewind();
    REQUIRE(fixture.playback.getProgress() == 0.f);
    REQUIRE(fixture.morph.getValue(Vertex::Time) == 0.f);
    REQUIRE(fixture.playback.startPlayback());
    const float retiredProgress = transport.progress();
    const double retiredEnvelope = transport.envelopePosition();
    const int retiredSeed = fixture.raw()[0]->getNoiseSeed();
    transport.retire();
    REQUIRE(fixture.notes.events.size() == 8);
    REQUIRE_FALSE(fixture.notes.events.back().on);
    REQUIRE_FALSE(transport.isPlaying());
    REQUIRE_FALSE(transport.isTimerRunning(CycleTransport::Timer::Main));
    REQUIRE_FALSE(transport.isTimerRunning(CycleTransport::Timer::Release));
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId));
    REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId));
    transport.tick(CycleTransport::Timer::Main, duration);
    transport.tick(CycleTransport::Timer::Release, duration);
    transport.retire();
    REQUIRE(transport.progress() == retiredProgress);
    REQUIRE(transport.envelopePosition() == retiredEnvelope);
    REQUIRE(fixture.raw()[0]->getNoiseSeed() == retiredSeed);
    REQUIRE(fixture.notes.events.size() == 8);
    const auto copies = MeshOperationDiagnostics::counts();
    REQUIRE(copies.deepMeshCopies == 0);
    REQUIRE(copies.jsonWrites == 0);
    REQUIRE(copies.xmlWrites == 0);
}

TEST_CASE("Real audition callbacks retire old Playback continuations before a same-role successor",
          "[cycle][playback-transport][playback-retirement]") {
    for (const bool onNoteOn : { true, false }) {
        DYNAMIC_SECTION("retire from note " << (onNoteOn ? "on" : "off")) {
            Fixture fixture;
            fixture.primary(Vertex::Time);
            fixture.repo.get<MidiKeyboard>("MidiKeyboard").setAuditionKey(67);
            auto& transport = fixture.playback.*member(Transport {});
            auto& keyboard = fixture.repo.get<AudioHub>("AudioHub").getKeyboardState();
            struct RetireAndRestart final : juce::MidiKeyboardState::Listener {
                RetireAndRestart(juce::MidiKeyboardState& keyboard, CycleTransport& transport,
                                 Fixture& fixture, bool onNoteOn) :
                        keyboard  (keyboard)
                    ,   transport (transport)
                    ,   fixture   (fixture)
                    ,   onNoteOn  (onNoteOn) {
                    keyboard.addListener(this);
                }
                ~RetireAndRestart() override { keyboard.removeListener(this); }
                void handleNoteOn(juce::MidiKeyboardState*, int, int, float) override { entered(true); }
                void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override { entered(false); }
                void entered(bool noteOn) {
                    if (!armed || noteOn != onNoteOn) {
                        return;
                    }
                    armed = false;
                    transport.retire();
                    successor = fixture.playback.startPlayback();
                    position = transport.progress();
                    envelope = transport.envelopePosition();
                    const auto rasterizers = fixture.raw();
                    for (std::size_t index = 0; index < rasterizers.size(); ++index) {
                        sources[index] = rasterizers[index]->snapshotView();
                    }
                }
                juce::MidiKeyboardState& keyboard;
                CycleTransport& transport;
                Fixture& fixture;
                bool onNoteOn;
                bool armed { true };
                bool successor {};
                float position {};
                double envelope {};
                std::array<Rasterization::SnapshotView, 3> sources;
            } probe(keyboard, transport, fixture, onNoteOn);
            if (!onNoteOn) {
                REQUIRE(fixture.playback.startPlayback());
                fixture.playback.setProgress(0.9f);
            }
            const auto before = fixture.raw()[0]->snapshotView();
            if (onNoteOn) {
                REQUIRE_FALSE(fixture.playback.startPlayback());
            } else {
                const float duration = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getVoiceLengthSeconds();
                transport.tick(CycleTransport::Timer::Main, duration * 0.2f);
            }
            REQUIRE(probe.successor);
            REQUIRE_FALSE(probe.armed);
            REQUIRE(transport.isPlaying());
            REQUIRE_FALSE(fixture.stoppedIcon());
            REQUIRE(transport.progress() == probe.position);
            REQUIRE(transport.envelopePosition() == probe.envelope);
            REQUIRE(transport.isTimerRunning(CycleTransport::Timer::Main));
            REQUIRE(fixture.playback.isTimerRunning(PlaybackPanel::MainTimerId));
            REQUIRE_FALSE(fixture.playback.isTimerRunning(PlaybackPanel::ReleaseTimerId));
            REQUIRE(fixture.notes.events.size() == 3);
            REQUIRE(fixture.notes.events[0].on);
            REQUIRE_FALSE(fixture.notes.events[1].on);
            REQUIRE(fixture.notes.events[2].on);
            REQUIRE(probe.sources[0].isSampleable());
            REQUIRE(probe.sources[0].waveY().size() > 0);
            REQUIRE(probe.sources[0].waveY().get() != before.waveY().get());
            const auto rasterizers = fixture.raw();
            for (std::size_t index = 0; index < rasterizers.size(); ++index) {
                const auto current = rasterizers[index]->snapshotView();
                const auto& successor = probe.sources[index];
                REQUIRE(current.waveX().get() == successor.waveX().get());
                REQUIRE(current.waveY().get() == successor.waveY().get());
                REQUIRE(current.isSampleable() == successor.isSampleable());
                REQUIRE(current.zeroIndex() == successor.zeroIndex());
                REQUIRE(current.oneIndex() == successor.oneIndex());
                REQUIRE(current.waveX().size() == successor.waveX().size());
                REQUIRE(current.waveY().size() == successor.waveY().size());
                for (int sample = 0; sample < current.waveY().size(); ++sample) {
                    REQUIRE(current.waveY()[sample] == successor.waveY()[sample]);
                }
            }
        }
    }
}


namespace {

void displaySelectionEvidence(Fixture& fixture, const Updates& canonical, const juce::String& phase) {
    auto& transport = fixture.playback.*member(Transport {});
    std::cout << "PlaybackDisplaySelection phase=" << phase
              << " core=" << juce::String(transport.progress(), 9)
              << " panel=" << juce::String(fixture.playback.getProgress(), 9)
              << " morphTime=" << juce::String(fixture.morph.getValue(Vertex::Time), 9)
              << " morphRed=" << juce::String(fixture.morph.getValue(Vertex::Red), 9)
              << " primary=" << fixture.morph.getPrimaryDimension()
              << " timeStages=" << canonical.count << '\n';
    evidence(fixture, phase);
    REQUIRE(fixture.playback.getProgress() == transport.progress());
    REQUIRE_FALSE(fixture.playback.isPlaying());
}

}

TEST_CASE("Original ordinary preset loads retain display progress from independent fresh contexts",
          "[cycle][original-playback][playback-display-selection][ordinary-load]") {
    const std::array<const char*, 3> contexts { "initial-time", "nonzero-time", "red-axis" };
    for (std::size_t context = 0; context < contexts.size(); ++context) {
        DYNAMIC_SECTION("fresh prefix=" << contexts[context]) {
            // Listener storage outlives the repository: no listener removal API.
            Updates canonical;
            Fixture fixture(false);
            auto& transport = fixture.playback.*member(Transport {});
            fixture.repo.get<Document>("Document").registerSavable(
                    &fixture.repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
            fixture.repo.get<VisualDspUpdater>("VisualDspUpdater").getTimeProcessor()->addListener(&canonical);
            REQUIRE(fixture.morph.getPrimaryDimension() == Vertex::Time);
            if (context == 1) {
                fixture.playback.setProgress(0.37f);
            } else if (context == 2) {
                // Accept Red while the Cello bindings are still valid.
                fixture.primary(Vertex::Red);
                REQUIRE(fixture.morph.getPrimaryDimension() == Vertex::Red);
            }
            const juce::String prefix = "playback-display-load-" + juce::String(contexts[context]) + "-";
            const float retained = transport.progress();
            displaySelectionEvidence(fixture, canonical, prefix + "before");
            const juce::File muted(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/MutedTrumpet.cyc");
            REQUIRE(fixture.repo.get<FileManager>("FileManager").openPreset(muted));
            displaySelectionEvidence(fixture, canonical, prefix + "after-muted");
            CHECK(fixture.morph.getPrimaryDimension() == Vertex::Time);
            CHECK(transport.progress() == retained);
            if (context != 2) {
                CHECK(transport.progress() != fixture.morph.getValue(Vertex::Time));
            }
            // No new input after ordinary replacement: the separately recorded
            // Phase dangling-borrow crash remains an open original backend bug.
        }
    }
}

TEST_CASE("Original prepared Muted transport follows two primary moves and survives Blue full updates",
          "[cycle][original-playback][playback-display-selection][prepared-pointer]") {
    Updates canonical;
    Fixture fixture(false, "MutedTrumpet.cyc");
    auto& transport = fixture.playback.*member(Transport {});
    fixture.repo.get<VisualDspUpdater>("VisualDspUpdater").getTimeProcessor()->addListener(&canonical);
    REQUIRE(fixture.morph.getPrimaryDimension() == Vertex::Time);
    const juce::String prefix("playback-display-input-muted-");
    const auto observe = [&](const char* phase) {
        displaySelectionEvidence(fixture, canonical, prefix + phase);
    };
    fixture.morph.setSize(480, 180);
    const auto flush = [&] {
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        fixture.morph.AsyncUIUpdater::handleUpdateNowIfNeeded();
    };
    const auto gesture = [&](int target, const char* name, bool primary) {
        auto* slider = dynamic_cast<juce::Slider*>(fixture.morph.getComponent(target));
        REQUIRE(slider != nullptr);
        REQUIRE(slider->isEnabled());
        REQUIRE(slider->getWidth() > 20);
        const auto pixel = [&](float value) {
            return juce::Point<int>(juce::roundToInt(slider->getPositionOfValue(value)), slider->getHeight() / 2);
        };
        const auto start = pixel(0.17f);
        const auto event = [&](juce::Point<int> point, int buttons) {
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), point.toFloat(),
                    juce::ModifierKeys(buttons), 1.f, 0.f, 0.f, 0.f, 0.f, slider, slider,
                    juce::Time(1), start.toFloat(), juce::Time(1), 1, buttons != 0 && point != start);
        };
        const auto stageCount = canonical.count;
        const auto copies = MeshOperationDiagnostics::counts();
        const float before = transport.progress();
        slider->mouseDown(event(start, juce::ModifierKeys::leftButtonModifier));
        flush();
        observe((juce::String(name) + "-down").toRawUTF8());
        double previous = slider->getValue();
        int move = 0;
        for (const float value : { 0.39f, 0.68f }) {
            slider->mouseDrag(event(pixel(value), juce::ModifierKeys::leftButtonModifier));
            flush();
            observe((juce::String(name) + "-move" + juce::String(++move)).toRawUTF8());
            REQUIRE(slider->getValue() != previous);
            previous = slider->getValue();
            if (primary) {
                CHECK(fixture.playback.getProgress() == fixture.morph.getValue(Vertex::Time));
                CHECK(canonical.count == stageCount);
            } else {
                CHECK(transport.progress() == before);
            }
        }
        slider->mouseUp(event(pixel(0.68f), 0));
        flush();
        observe((juce::String(name) + "-up").toRawUTF8());
        if (primary) {
            CHECK(canonical.count == stageCount);
        } else {
            CHECK(canonical.count > stageCount);
            CHECK(transport.progress() == before);
        }
        const auto after = MeshOperationDiagnostics::counts();
        CHECK(after.deepMeshCopies == copies.deepMeshCopies);
        CHECK(after.jsonWrites == copies.jsonWrites);
        CHECK(after.xmlWrites == copies.xmlWrites);
    };
    gesture(CycleTour::TargSliderY, "time-primary", true);
    gesture(CycleTour::TargSliderB, "blue-full-update", false);
}
