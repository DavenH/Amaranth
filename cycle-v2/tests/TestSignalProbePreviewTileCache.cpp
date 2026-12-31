#include <catch2/catch_test_macros.hpp>
#include <UI/Panels/ScalarSurfaceMaterial.h>

#include "UI/SignalProbePreviewTileCache.h"
#include "UI/WaveformColourStyles.h"

using namespace CycleV2;

namespace {

GraphPreviewResult::SignalProbePreview makePreview() {
    GraphPreviewResult::SignalProbePreview preview;
    preview.probeId = "spy-1";
    preview.values = { 0.1f, 0.4f, 0.8f, 0.3f };
    preview.gridColumns = 2;
    preview.gridRows = 2;
    preview.domain = PortDomain::MeshField;
    preview.channelLayout = ChannelLayout::Mono;
    preview.sourceRole = PreviewModuleRole::MeshSurface;
    preview.frequencySampling = TraversalGridFrequencySampling::LinearBins;
    preview.frequencyMidiNote = 48;
    preview.connected = true;
    return preview;
}

}

TEST_CASE("Spy preview tile cache reuses only complete presentation keys",
        "[cycle-v2][canvas][performance][cache]") {
    SignalProbePreviewTileCache cache;
    GraphPreviewResult::SignalProbePreview preview = makePreview();
    NodeRenderSemantic semantic {
            PortDomain::MeshField,
            RenderScalePolicy::Bipolar,
            RenderSemanticRole::Generic
    };
    const Rectangle<int> bounds { 12, 24, 180, 120 };
    const auto access = [&](float scale = 1.f) {
        return cache.access(preview, semantic, bounds, scale);
    };

    cache.beginFrame();
    const SignalProbePreviewTileCacheAccess first = access();
    REQUIRE_FALSE(first.hit);
    Graphics cachedGraphics(*first.image);
    cachedGraphics.fillAll(Colours::red);
    Image output(Image::ARGB, 220, 180, true);
    Graphics outputGraphics(output);
    outputGraphics.setColour(Colours::white.withAlpha(0.2f));
    cache.draw(outputGraphics, first);
    REQUIRE(output.getPixelAt(bounds.getCentreX(), bounds.getCentreY()) == Colours::red);
    REQUIRE(cache.endFrame().misses == 1);

    cache.beginFrame();
    REQUIRE(access().hit);
    REQUIRE(cache.endFrame().hits == 1);

    cache.clear();
    cache.beginFrame();
    REQUIRE_FALSE(access().hit);
    REQUIRE(cache.endFrame().misses == 1);

    cache.beginFrame();
    preview.values[1] = 0.5f;
    REQUIRE_FALSE(access().hit);
    preview.gridColumns = 4;
    REQUIRE_FALSE(access().hit);
    preview.gridRows = 1;
    REQUIRE_FALSE(access().hit);
    preview.domain = PortDomain::SpectralMagnitudeSignal;
    REQUIRE_FALSE(access().hit);
    preview.channelLayout = ChannelLayout::LinkedStereo;
    REQUIRE_FALSE(access().hit);
    preview.sourceRole = PreviewModuleRole::SignalSpy;
    REQUIRE_FALSE(access().hit);
    preview.frequencySampling = TraversalGridFrequencySampling::LogarithmicBins;
    REQUIRE_FALSE(access().hit);
    preview.frequencyMidiNote = 60;
    REQUIRE_FALSE(access().hit);
    preview.connected = false;
    REQUIRE_FALSE(access().hit);
    semantic.domain = PortDomain::TimeSignal;
    REQUIRE_FALSE(access().hit);
    semantic.scalePolicy = RenderScalePolicy::Unipolar;
    REQUIRE_FALSE(access().hit);
    semantic.role = RenderSemanticRole::TimeWaveform;
    REQUIRE_FALSE(access().hit);
    REQUIRE_FALSE(access(2.f).hit);
    REQUIRE_FALSE(cache.access(preview, semantic, bounds.translated(1, 0), 2.f).hit);
    REQUIRE(cache.endFrame().misses == 14);

    cache.beginFrame();
    REQUIRE(cache.endFrame().hits == 0);
    cache.beginFrame();
    REQUIRE_FALSE(access(2.f).hit);
    REQUIRE(cache.endFrame().misses == 1);
}

TEST_CASE("Waveform Spy tiles reuse immutable captures and invalidate changed samples",
        "[cycle-v2][waveform][cache]") {
    SignalProbePreviewTileCache cache;
    auto preview = makePreview();
    preview.waveform = std::make_shared<const std::vector<float>>(std::initializer_list<float> { -1.f, 1.f });
    const NodeRenderSemantic semantic { PortDomain::TimeSignal, RenderScalePolicy::Bipolar,
            RenderSemanticRole::Generic };
    const Rectangle<int> bounds { 0, 0, 180, 120 };
    cache.beginFrame();
    REQUIRE_FALSE(cache.access(preview, semantic, bounds, 2.f).hit);
    REQUIRE(cache.access(preview, semantic, bounds, 2.f).hit);
    preview.waveform = std::make_shared<const std::vector<float>>(*preview.waveform);
    REQUIRE(cache.access(preview, semantic, bounds, 2.f).hit);
    preview.waveform = std::make_shared<const std::vector<float>>(std::initializer_list<float> { -0.5f, 1.f });
    REQUIRE_FALSE(cache.access(preview, semantic, bounds, 2.f).hit);
    const auto originalStyle = WaveformColourStyles::current();
    WaveformColourStyles::setCurrent(WaveformColourStyles::Style::Blues);
    REQUIRE_FALSE(cache.access(preview, semantic, bounds, 2.f).hit);
    REQUIRE(cache.access(preview, semantic, bounds, 2.f).hit);
    WaveformColourStyles::setCurrent(originalStyle);
    preview.waveform.reset();
    REQUIRE_FALSE(cache.access(preview, semantic, bounds, 2.f).hit);
}

TEST_CASE("Cyclogram Spy tiles follow the shared surface material selection",
        "[cycle-v2][surface][cache]") {
    SignalProbePreviewTileCache cache;
    const auto preview = makePreview();
    const NodeRenderSemantic semantic { PortDomain::TimeSignal, RenderScalePolicy::Bipolar,
            RenderSemanticRole::Generic };
    const Rectangle<int> bounds { 0, 0, 180, 120 };
    cache.beginFrame();
    REQUIRE_FALSE(cache.access(preview, semantic, bounds, 2.f).hit);
    REQUIRE(cache.access(preview, semantic, bounds, 2.f).hit);
    const auto previous = ScalarSurfaceMaterial::timeSurfaceStyle();
    ScalarSurfaceMaterial::setTimeSurfaceStyle(previous == ScalarSurfaceTimeStyle::BlueDepth
            ? ScalarSurfaceTimeStyle::Greyscale : ScalarSurfaceTimeStyle::BlueDepth);
    REQUIRE_FALSE(cache.access(preview, semantic, bounds, 2.f).hit);
    REQUIRE(cache.access(preview, semantic, bounds, 2.f).hit);
    ScalarSurfaceMaterial::setTimeSurfaceStyle(previous);
}

TEST_CASE("A zoomed Spy preview refreshes after settling or when its signal changes",
        "[cycle-v2][canvas][performance][cache][zoom]") {
    SignalProbePreviewTileCache cache;
    auto preview = makePreview();
    const auto tile = [&](int size, bool zooming) {
        cache.beginFrame();
        const auto result = cache.access(preview, {}, { size, size }, 2.f, zooming);
        cache.endFrame();
        return result;
    };
    REQUIRE_FALSE(tile(40, false).hit);
    REQUIRE(tile(90, true).hit);
    preview.values.front() = 0.95f;
    REQUIRE_FALSE(tile(100, true).hit);
    REQUIRE(tile(120, true).hit);
    const auto settled = tile(120, false);
    REQUIRE_FALSE(settled.hit);
    REQUIRE(settled.image->getWidth() == 240);
}
