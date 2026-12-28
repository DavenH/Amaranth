// Original C1 Envelope3D display characterization through the real host lifecycle.
// Observe C1's normal E3 lifecycle BEFORE a separately labelled explicit update.
#include <cstring>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../../Curve/Rasterization/Rasterizer/E3Rasterizer.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../Inter/EnvelopeInter3D.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/Envelope3D.h"

namespace {

namespace Trace = OriginalSurfaceInteractionTrace;

juce::var bounds(const juce::Component& component) {
    const auto value = component.getBounds();
    return juce::Array<juce::var> { value.getX(), value.getY(), value.getWidth(), value.getHeight() };
}

juce::var morph(const MorphPosition& position) {
    juce::Array<juce::var> result;
    for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        result.add(juce::Array<juce::var> { position[axis].getCurrentValue(),
                position[axis].getTargetValue(), position.depthAt(axis) });
    }
    return result;
}

struct Evidence {
    explicit Evidence(OriginalSurfaceAuthoring::Fixture& fixture) :
            fixture (fixture)
        ,   main    (fixture.repo.get<MainPanel>("MainPanel"))
        ,   curve   (fixture.repo.get<Envelope2D>("Envelope2D"))
        ,   surface (fixture.repo.get<Envelope3D>("Envelope3D"))
        ,   input2D (fixture.repo.get<EnvelopeInter2D>("EnvelopeInter2D"))
        ,   input3D (fixture.repo.get<EnvelopeInter3D>("EnvelopeInter3D"))
        ,   e3      (fixture.repo.get<E3Rasterizer>("E3Rasterizer")) {
    }

    juce::String captureColumns() {
        const juce::ScopedLock lock(e3.getArrayLock());
        const auto packed = e3.getArray();
        juce::Array<juce::var> columns;
        int offset = 0;
        for (const auto& column : e3.getColumns()) {
            REQUIRE(offset + column.size() <= packed.size());
            REQUIRE(column.get() == packed.get() + offset);
            columns.add(Trace::object({ { "offset", offset }, { "samples", column.size() },
                    { "x", column.x }, { "key", int(column.midiKey) },
                    { "latency", column.latency }, { "averagePower", column.averagePower } }));
            offset += column.size();
        }
        REQUIRE(offset == packed.size());
        const juce::MemoryBlock bytes(packed.get(), std::size_t(packed.size()) * sizeof(float));
        const auto product = Trace::object({ { "columns", columns }, { "samples", packed.size() },
                { "nativeFloat32", bytes.toBase64Encoding() } });
        const auto encoded = juce::JSON::toString(product, false);
        const auto identity = juce::SHA256(encoded.toRawUTF8(), encoded.getNumBytesAsUTF8()).toHexString();
        products->setProperty(identity, product);
        return identity;
    }

    void record(const char* phase, bool explicitUpdate = false) {
        const auto& settings = fixture.repo.get<Settings>("Settings");
        const auto* props = fixture.library.getCurrentEnvProps(input2D.layerType);
        const auto* mesh = input3D.getMesh();
        REQUIRE(props != nullptr);
        REQUIRE(mesh != nullptr);
        juce::Array<juce::var> work;
        for (const auto& stage : fixture.work) {
            work.add(juce::Array<juce::var> { juce::int64(stage.updates),
                    juce::int64(stage.reductions), juce::int64(stage.restores) });
        }
        phases.add(Trace::object({ { "phase", phase }, { "explicitE3Update", explicitUpdate },
                { "primary", settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis) },
                { "group", settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup) },
                { "input2DGroup", input2D.layerType }, { "input3DGroup", input3D.layerType },
                { "propsActive", props->active }, { "input3DActive", input3D.isCurrentMeshActive() },
                { "mainBounds", bounds(main) }, { "controlsBounds", bounds(*curve.getControlsComponent()) },
                { "curveBounds", bounds(*curve.getZoomPanel()) },
                { "surfaceBounds", bounds(*surface.getZoomPanel()) },
                { "curveMounted", curve.getZoomPanel()->getParentComponent() == &main },
                { "surfaceMounted", surface.getZoomPanel()->getParentComponent() == &main },
                { "delegateVisible", surface.isVisible() },
                { "waveDrawableWidth", fixture.wave.getWindowWidthPixels() },
                { "surfaceDrawableWidth", int(surface.sxnz(1.f) - surface.sxnz(0.f)) },
                { "baseMorph", morph(e3.getMorphPosition()) },
                { "detailReduced", input3D.isDetailReduced() }, { "increment", e3.getIncrement() },
                { "dimensions", juce::Array<juce::var> { input3D.dims.x, input3D.dims.y } },
                { "meshVertices", mesh->getNumVerts() }, { "meshCubes", mesh->getNumCubes() },
                { "columnProduct", captureColumns() }, { "stageHooks", work } }));
        write(false);
    }

    void drainUi() {
        input2D.AsyncUIUpdater::handleUpdateNowIfNeeded();
        input3D.AsyncUIUpdater::handleUpdateNowIfNeeded();
        fixture.settle();
    }

    void explicitUpdate(const char* phase) {
        e3.performUpdate(Update);
        record(phase, true);
        const int width = fixture.wave.getWindowWidthPixels();
        REQUIRE(width > 1);
        const juce::ScopedLock lock(e3.getArrayLock());
        REQUIRE(e3.getColumns().size() == std::size_t(width / e3.getIncrement()));
        for (const auto& column : e3.getColumns()) {
            REQUIRE(column.size() == 128);
        }
    }

    void write(bool compare) const {
        const auto content = juce::JSON::toString(Trace::object({
                { "schema", "OriginalEnvelopeSurfaceDisplay.v1" },
                { "prefix", "Cello OriginalSurface Fixture Time/Time; forced 1920x1016 Main layout; actual Pitch then Volume button callbacks; actual enable callback; no authoring" },
                { "phases", phases }, { "columnProducts", juce::var(products.get()) } }), false) + "\n";
        const auto bytes = std::size_t(content.getNumBytesAsUTF8());
        const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_ENVELOPE_SURFACE_EVIDENCE_DIR", {});
        if (output.isNotEmpty()) {
            const juce::File directory(output);
            REQUIRE(directory.createDirectory().wasOk());
            REQUIRE(directory.getChildFile("volume-display.json").replaceWithData(content.toRawUTF8(), bytes));
        }
        const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_ENVELOPE_SURFACE_ORIGINAL_DIR", {});
        if (compare && original.isNotEmpty()) {
            juce::MemoryBlock expected;
            REQUIRE(juce::File(original).getChildFile("volume-display.json").loadFileAsData(expected));
            REQUIRE(expected.getSize() == bytes);
            REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
        }
    }

    OriginalSurfaceAuthoring::Fixture& fixture;
    MainPanel& main;
    Envelope2D& curve;
    Envelope3D& surface;
    EnvelopeInter2D& input2D;
    EnvelopeInter3D& input3D;
    E3Rasterizer& e3;
    juce::Array<juce::var> phases;
    juce::DynamicObject::Ptr products { new juce::DynamicObject() };
};

}

TEST_CASE("Original Envelope3D display separates normal primary lifecycle from explicit preparation",
          "[cycle][original-envelope-surface-display]") {
    ColdBootstrapProof::PrivateHome home;
    OriginalSurfaceAuthoring::Fixture fixture("Cello", OriginalSurfaceAuthoring::Domain::Time, Vertex::Time);
    Evidence evidence(fixture);
    {
        const juce::ScopedValueSetter<bool> force(evidence.main.getForceResizeFlag(), true);
        evidence.main.setSize(1920, 1016);
    }
    for (const int target : { CycleTour::TargPitch, CycleTour::TargVol }) {
        auto* button = dynamic_cast<juce::Button*>(evidence.curve.getComponent(target));
        REQUIRE(button != nullptr);
        evidence.input2D.buttonClicked(button);
        evidence.drainUi();
    }
    REQUIRE(evidence.input2D.layerType == LayerGroups::GroupVolume);
    if (!evidence.input2D.isCurrentMeshActive()) {
        evidence.input2D.triggerButton(CycleTour::IdBttnEnable);
        evidence.drainUi();
    }
    evidence.record("time-volume-lifecycle");
    evidence.main.setPrimaryDimension(Vertex::Red, true);
    evidence.record("red-switch-return");
    evidence.drainUi();
    evidence.record("red-switch-ui");
    evidence.explicitUpdate("red-explicit-update");
    evidence.input2D.triggerButton(CycleTour::IdBttnEnable);
    evidence.record("disabled-return");
    evidence.drainUi();
    evidence.record("disabled-ui");
    REQUIRE_FALSE(evidence.input2D.isCurrentMeshActive());
    REQUIRE(evidence.input3D.isCurrentMeshActive());
    evidence.explicitUpdate("disabled-red-explicit-update");
    evidence.main.setPrimaryDimension(Vertex::Blue, true);
    evidence.record("blue-switch-return");
    evidence.drainUi();
    evidence.record("blue-switch-ui");
    evidence.explicitUpdate("blue-explicit-update");
    evidence.input2D.triggerButton(CycleTour::IdBttnEnable);
    evidence.drainUi();
    evidence.main.setPrimaryDimension(Vertex::Time, true);
    evidence.record("time-switch-return");
    evidence.drainUi();
    evidence.record("time-switch-ui");
    evidence.write(true);
    std::cout << "OriginalEnvelopeSurfaceDisplay volume-display.json phases=" << evidence.phases.size() << '\n';
}

TEST_CASE("Original Envelope3D retains a restored ordinary WavePitch mesh display",
          "[cycle][original-envelope-surface-wave-pitch-display]") {
    ColdBootstrapProof::PrivateHome home;
    OriginalSurfaceAuthoring::Fixture fixture("Cello", OriginalSurfaceAuthoring::Domain::Time, Vertex::Time);
    Evidence evidence(fixture);
    {
        const juce::ScopedValueSetter<bool> force(evidence.main.getForceResizeFlag(), true);
        evidence.main.setSize(1920, 1016);
    }
    evidence.input2D.switchedEnvelope(LayerGroups::GroupWavePitch, true, true);
    evidence.drainUi();
    REQUIRE(evidence.input2D.layerType == LayerGroups::GroupWavePitch);
    REQUIRE(evidence.input3D.getMesh() != nullptr);
    evidence.main.setPrimaryDimension(Vertex::Red, true);
    evidence.drainUi();
    const auto product = evidence.captureColumns();
    const auto content = juce::JSON::toString(Trace::object({
            { "schema", "OriginalEnvelopeSurfaceWavePitchDisplay.v1" },
            { "prefix", "Cello OriginalSurface Fixture; forced 1920x1016 Main layout; public forced WavePitch restoration then Red; ordinary UI drain; no explicit E3 Update" },
            { "phases", juce::Array<juce::var> { Trace::object({
                    { "phase", "wave-pitch-red-switch-ui" },
                    { "primary", Vertex::Red }, { "group", evidence.input2D.layerType },
                    { "waveDrawableWidth", fixture.wave.getWindowWidthPixels() },
                    { "baseMorph", morph(evidence.e3.getMorphPosition()) },
                    { "meshVertices", evidence.input3D.getMesh()->getNumVerts() },
                    { "meshCubes", evidence.input3D.getMesh()->getNumCubes() },
                    { "columnProduct", product } }) } },
            { "columnProducts", juce::var(evidence.products.get()) } }), false) + "\n";
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_ENVELOPE_SURFACE_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile("wave-pitch-display.json").replaceWithData(
                content.toRawUTF8(), std::size_t(content.getNumBytesAsUTF8())));
    }
    std::cout << "OriginalEnvelopeSurfaceWavePitchDisplay wave-pitch-display.json phases=1\n";
}
