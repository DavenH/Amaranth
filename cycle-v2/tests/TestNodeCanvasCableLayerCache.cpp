#include <catch2/catch_test_macros.hpp>

#include "UI/NodeCanvasCableLayerCache.h"

using namespace CycleV2;

namespace {

NodeSceneEdge makeSceneEdge(int edgeIndex = 4, float xOffset = 0.f) {
    NodeSceneEdge edge;
    edge.edgeIndex = edgeIndex;
    edge.source = { 20.f + xOffset, 40.f };
    edge.destination = { 80.f + xOffset, 120.f };
    edge.cablePath.startNewSubPath(edge.source);
    edge.cablePath.cubicTo(
            { 35.f + xOffset, 40.f },
            { 65.f + xOffset, 120.f },
            edge.destination);
    return edge;
}

}

TEST_CASE("Cable layer cache reuses only complete presentation keys",
        "[cycle-v2][canvas][performance][cache]") {
    NodeCanvasCableLayerCache cache;
    NodeSceneEdge edge = makeSceneEdge();
    NodeCableStyle style { Colours::cyan, false, false, false, false };
    Rectangle<float> bounds { 0.f, 20.f, 200.f, 120.f };
    const auto access = [&](float zoom = 0.58f, float scale = 1.f) {
        return cache.access(edge, style, bounds, zoom, scale);
    };

    cache.beginFrame({ 0, 0, 220, 180 }, 1.f);
    const NodeCanvasCableLayerCacheAccess first = access();
    REQUIRE_FALSE(first.hit);
    Graphics cachedGraphics(*first.image);
    cachedGraphics.fillAll(Colours::red);
    const NodeCanvasCableLayerCacheFrame firstFrame = cache.endFrame();
    REQUIRE(firstFrame.spriteStats.misses == 1);
    REQUIRE_FALSE(firstFrame.compositeHit);
    Image output(Image::ARGB, 220, 180, true);
    Graphics outputGraphics(output);
    outputGraphics.setColour(Colours::white.withAlpha(0.15f));
    cache.drawComposite(outputGraphics, firstFrame);
    REQUIRE(output.getPixelAt(
            roundToInt(bounds.getCentreX()),
            roundToInt(bounds.getCentreY())) == Colours::red);

    cache.beginFrame({ 0, 0, 220, 180 }, 1.f);
    REQUIRE(access().hit);
    const NodeCanvasCableLayerCacheFrame hitFrame = cache.endFrame();
    REQUIRE(hitFrame.spriteStats.hits == 1);
    REQUIRE(hitFrame.compositeHit);

    edge = makeSceneEdge(4, 17.25f);
    bounds = bounds.translated(17.25f, 0.f);
    cache.beginFrame({ 0, 0, 240, 180 }, 1.f);
    REQUIRE(access().hit);
    const NodeCanvasCableLayerCacheFrame translatedFrame = cache.endFrame();
    REQUIRE(translatedFrame.spriteStats.hits == 1);
    REQUIRE_FALSE(translatedFrame.compositeHit);
    REQUIRE(translatedFrame.drawEntries);
    Image translatedOutput(Image::ARGB, 240, 180, true);
    Graphics translatedGraphics(translatedOutput);
    translatedGraphics.setColour(Colours::white.withAlpha(0.15f));
    cache.drawComposite(translatedGraphics, translatedFrame);
    REQUIRE(translatedOutput.getPixelAt(
            roundToInt(bounds.getCentreX()),
            roundToInt(bounds.getCentreY())) == Colours::red);

    cache.beginFrame({ 0, 0, 240, 180 }, 1.f);
    REQUIRE(access().hit);
    const NodeCanvasCableLayerCacheFrame translatedRebuild = cache.endFrame();
    REQUIRE_FALSE(translatedRebuild.compositeHit);
    REQUIRE_FALSE(translatedRebuild.drawEntries);

    cache.beginFrame({ 0, 0, 240, 180 }, 1.f);
    REQUIRE(access().hit);
    REQUIRE(cache.endFrame().compositeHit);

    bounds.setWidth(bounds.getWidth() + 1.f);
    cache.beginFrame({ 0, 0, 240, 180 }, 1.f);
    REQUIRE_FALSE(access().hit);
    REQUIRE(cache.endFrame().spriteStats.misses == 1);

    cache.beginFrame({ 0, 0, 220, 180 }, 1.f);
    style.selected = true;
    REQUIRE_FALSE(access().hit);
    edge.destination.x += 1.f;
    REQUIRE_FALSE(access().hit);
    edge.cablePath.lineTo(edge.destination);
    REQUIRE_FALSE(access().hit);
    edge.destinationPortLike = false;
    REQUIRE_FALSE(access().hit);
    edge.destinationBundleIncludesYellow = false;
    REQUIRE_FALSE(access().hit);
    REQUIRE_FALSE(access(0.72f).hit);
    const NodeCanvasCableLayerCacheFrame changedFrame = cache.endFrame();
    REQUIRE(changedFrame.spriteStats.misses == 6);
    REQUIRE_FALSE(changedFrame.compositeHit);

    cache.beginFrame({ 0, 0, 220, 180 }, 2.f);
    REQUIRE_FALSE(access(0.72f, 2.f).hit);
    const NodeCanvasCableLayerCacheFrame scaledFrame = cache.endFrame();
    REQUIRE(scaledFrame.spriteStats.misses == 1);
    REQUIRE_FALSE(scaledFrame.compositeHit);

    cache.beginFrame({ 0, 0, 220, 180 }, 2.f);
    const NodeCanvasCableLayerCacheFrame emptyFrame = cache.endFrame();
    REQUIRE(emptyFrame.spriteStats.hits == 0);
    REQUIRE_FALSE(emptyFrame.compositeHit);
    cache.beginFrame({ 0, 0, 220, 180 }, 2.f);
    REQUIRE_FALSE(access(0.72f, 2.f).hit);
    REQUIRE(cache.endFrame().spriteStats.misses == 1);
}

TEST_CASE("Cable composite cache invalidates ordered visible membership",
        "[cycle-v2][canvas][performance][cache]") {
    NodeCanvasCableLayerCache cache;
    NodeSceneEdge first = makeSceneEdge(1, 0.f);
    NodeSceneEdge second = makeSceneEdge(2, 120.f);
    const Rectangle<float> firstBounds { 0.f, 20.f, 100.f, 120.f };
    const Rectangle<float> secondBounds { 120.f, 20.f, 100.f, 120.f };
    NodeCableStyle style { Colours::cyan, false, false, false, false };
    const Rectangle<int> visibleBounds { 0, 0, 240, 180 };
    const auto access = [&](const NodeSceneEdge& edge, Rectangle<float> bounds, Colour colour) {
        const NodeCanvasCableLayerCacheAccess result = cache.access(
                edge,
                style,
                bounds,
                0.58f,
                1.f);
        if (!result.hit) {
            Graphics spriteGraphics(*result.image);
            spriteGraphics.fillAll(colour);
        }
        return result;
    };

    cache.beginFrame(visibleBounds, 1.f);
    REQUIRE_FALSE(access(first, firstBounds, Colours::red).hit);
    REQUIRE_FALSE(access(second, secondBounds, Colours::blue).hit);
    const NodeCanvasCableLayerCacheFrame initial = cache.endFrame();
    REQUIRE_FALSE(initial.compositeHit);
    Image initialOutput(Image::ARGB, 240, 180, true);
    Graphics initialGraphics(initialOutput);
    cache.drawComposite(initialGraphics, initial);
    REQUIRE(initialOutput.getPixelAt(
            roundToInt(firstBounds.getCentreX()),
            roundToInt(firstBounds.getCentreY())) == Colours::red);
    REQUIRE(initialOutput.getPixelAt(
            roundToInt(secondBounds.getCentreX()),
            roundToInt(secondBounds.getCentreY())) == Colours::blue);

    cache.beginFrame(visibleBounds, 1.f);
    REQUIRE(access(first, firstBounds, Colours::red).hit);
    REQUIRE(access(second, secondBounds, Colours::blue).hit);
    REQUIRE(cache.endFrame().compositeHit);

    cache.beginFrame(visibleBounds, 1.f);
    REQUIRE(access(second, secondBounds, Colours::blue).hit);
    REQUIRE(access(first, firstBounds, Colours::red).hit);
    REQUIRE_FALSE(cache.endFrame().compositeHit);

    cache.beginFrame(visibleBounds, 1.f);
    REQUIRE(access(first, firstBounds, Colours::red).hit);
    const NodeCanvasCableLayerCacheFrame removed = cache.endFrame();
    REQUIRE_FALSE(removed.compositeHit);
    Image removedOutput(Image::ARGB, 240, 180, true);
    Graphics removedGraphics(removedOutput);
    cache.drawComposite(removedGraphics, removed);
    REQUIRE(removedOutput.getPixelAt(
            roundToInt(firstBounds.getCentreX()),
            roundToInt(firstBounds.getCentreY())) == Colours::red);
    REQUIRE(removedOutput.getPixelAt(
            roundToInt(secondBounds.getCentreX()),
            roundToInt(secondBounds.getCentreY())) == Colours::transparentBlack);

    cache.beginFrame({ 0, 0, 80, 180 }, 1.f);
    REQUIRE(access(first, firstBounds, Colours::red).hit);
    const NodeCanvasCableLayerCacheFrame clipped = cache.endFrame();
    REQUIRE_FALSE(clipped.compositeHit);
    REQUIRE(clipped.compositeBounds == Rectangle<int>(0, 20, 80, 120));
}

TEST_CASE("A fixed-size viewport can pan along a clipped cable",
        "[cycle-v2][canvas][performance][cache][zoom]") {
    NodeCanvasCableLayerCache cache;
    const auto paint = [&](float offset) {
        cache.beginFrame({ 35, 40, 20, 80 }, 2.f);
        const auto tile = cache.access(makeSceneEdge(4, offset), { Colours::cyan },
                { 35.f, 40.f, 20.f, 80.f }, 0.58f, 2.f);
        cache.endFrame();
        return tile.hit;
    };
    REQUIRE_FALSE(paint(0.f));
    REQUIRE(paint(0.f));
    REQUIRE_FALSE(paint(10.f));
    REQUIRE(paint(10.f));
}
