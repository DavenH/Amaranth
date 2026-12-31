#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <set>

#include <App/AppConstants.h>
#include <Curve/Mesh/Mesh.h>
#include <Util/Arithmetic.h>

#include "Graph/DefaultOutputProbeResolver.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphEdgeIndex.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphCommandDispatcher.h"
#include "Graph/GraphDocument.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Graph/NodeDefinition.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasUtilityDock.h"
#include "UI/EnvelopePurposeIconRenderer.h"
#include "UI/EnvelopePurposeSelector.h"
#include "UI/EffectEnableButton.h"
#include "UI/EditorChromeLayout.h"
#include "UI/Editors/PropertySegmentedSelector.h"
#include "UI/GuideRelationshipPresentation.h"
#include "UI/GuideCurveShelf.h"
#include "UI/NodeCanvasScene.h"
#include "UI/NodePortGeometry.h"
#include "UI/NodeCanvasEditorCoordinator.h"
#include "UI/NodeCanvasCursorPolicy.h"
#include "UI/NodeCanvasPresentation.h"
#include "UI/NodeCableRenderer.h"
#include "UI/NodeCanvasViewport.h"
#include "UI/ModulationCableBundle.h"
#include "UI/NodeInputQuickCreate.h"
#include "UI/NodeIconRenderer.h"
#include "UI/NodePalette.h"
#include "UI/NodePaletteEntryIconRenderer.h"
#include "UI/NodePreviewRenderer.h"
#include "UI/NodeViewModule.h"
#include "UI/SignalProbeDetailView.h"
#include "UiIconData.h"
#include "UI/SignalProbeCanvas.h"
#include "UI/TransformCompactEditor.h"
#include "UI/VoiceContextCompactEditor.h"
#include "UI/WorkspaceDock.h"
#include "UI/WorkspaceDockKeyboardNavigation.h"
#include "Runtime/GraphPresentationModel.h"
#include "Runtime/GraphPreviewExecutor.h"
#include "Runtime/PreviewPitchContextIndex.h"
#include "Runtime/PreviewPitchResolver.h"

using namespace CycleV2;

TEST_CASE("Voice Context ports place Unison before Pitch and Scratch",
        "[cycle-v2][canvas][ports][voice-context][regression]") {
    const Node voice = GraphNodeFactory().createNode(
            NodeKind::VoiceContext, "voice", { 100.f, 100.f });
    const std::vector<String> expected { "modulation", "unison", "pitch", "scratch" };
    REQUIRE(voice.inputs.size() == expected.size());
    for (size_t index = 0; index < expected.size(); ++index) {
        REQUIRE(voice.inputs[index].id == expected[index]);
        REQUIRE(NodeCanvasScene::portWorldCentre(voice, voice.inputs[index]).y
                == Catch::Approx(voice.bounds.getY()
                        + NodePortGeometry::firstSidePortOffset
                        + (float) index * NodePortGeometry::sidePortSpacing));
    }
}

TEST_CASE("Voice Context quick-create badges hit the intended port at normal zoom",
        "[cycle-v2][canvas][ports][voice-context][regression]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::VoiceContext, "voice", { 300.f, 200.f }));
    NodeCanvasViewport viewport;
    NodeCanvasScene sceneBuilder;
    const Node& voice = *graph.findNode("voice");

    for (const float zoom : { 0.18f, 0.43f, 1.f }) {
        viewport.setTransform({}, zoom);
        const auto& scene = sceneBuilder.build(graph, viewport);
        for (const Port& port : voice.inputs) {
            const Point<float> centre = viewport.toScreen(
                    NodeCanvasScene::portWorldCentre(voice, port));
            const Point<float> badgeCentre { centre.x - 13.f, centre.y };
            const auto hit = NodeCanvasHitTester().hitTest(scene, badgeCentre);
            REQUIRE(hit.has_value());
            REQUIRE(hit->kind == NodeSceneTargetKind::InputPort);
            REQUIRE(hit->portId == port.id);
            REQUIRE(hit->bounds.getHeight()
                    <= NodePortGeometry::sidePortSpacing * viewport.getZoom() + 0.01f);
        }
    }
}

TEST_CASE("Trimesh quick-create badges hit Scratch and Mod Triple sockets",
        "[cycle-v2][canvas][ports][trimesh][regression]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh, "mesh", { 300.f, 200.f }));
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "dimensionCount", "Dimensions", "3").succeeded());
    const Node& mesh = *graph.findNode("mesh");
    NodeCanvasViewport viewport;
    NodeCanvasScene sceneBuilder;

    for (const float zoom : { 0.43f, 1.f }) {
        viewport.setTransform({}, zoom);
        const auto& scene = sceneBuilder.build(graph, viewport);
        for (const String& portId : { String("scratch"), ModulationCableBundle::portId() }) {
            const PortAddress destination { mesh.id, portId, true };
            const Point<float> socket = viewport.toScreen(
                    NodeInputQuickCreate::socketWorldCentre(mesh, destination));
            const Point<float> badge = NodeInputQuickCreate::badgeBounds(
                    socket, zoom).getCentre();
            const auto hit = NodeCanvasHitTester().hitTest(scene, badge);
            REQUIRE(hit.has_value());
            REQUIRE(hit->kind == NodeSceneTargetKind::InputPort);
            REQUIRE(hit->portAddress().nodeId == mesh.id);
            REQUIRE(hit->portAddress().portId == portId);
        }
    }
}

TEST_CASE("Node canvas Shift cursor preserves adjustment priority",
        "[cycle-v2][canvas][cursor]") {
    REQUIRE(NodeCanvasCursorPolicy::cursorFor(
            false, ModifierKeys::shiftModifier)
            == NodeCanvasCursorKind::AddToSelection);
    REQUIRE(NodeCanvasCursorPolicy::cursorFor(
            false, {})
            == NodeCanvasCursorKind::Normal);
    REQUIRE(NodeCanvasCursorPolicy::cursorFor(
            true, ModifierKeys::shiftModifier)
            == NodeCanvasCursorKind::VerticalAdjust);
}

TEST_CASE("EQ response preview does not require a Curve model",
        "[cycle-v2][canvas][equalizer][regression]") {
    REQUIRE_FALSE(NodePreviewRenderer::requiresCurveModel(NodeKind::Equalizer));
    REQUIRE(NodePreviewRenderer::requiresCurveModel(NodeKind::Envelope));
    REQUIRE(NodePreviewRenderer::requiresCurveModel(NodeKind::Waveshaper));
}

namespace {

uint64_t imageChecksum(const Image& image) {
    const Image::BitmapData pixels(image, Image::BitmapData::readOnly);
    uint64_t checksum = 1469598103934665603ULL;

    for (int y = 0; y < pixels.height; ++y) {
        for (int x = 0; x < pixels.width; ++x) {
            checksum ^= pixels.getPixelColour(x, y).getARGB();
            checksum *= 1099511628211ULL;
        }
    }

    return checksum;
}

TEST_CASE("Canvas spies leave the full canvas available", "[cycle-v2][canvas][probe]") {
    const Rectangle<float> workspace { 0.f, 0.f, 1200.f, 800.f };
    const WorkspaceDockLayout dock = WorkspaceDock::layout(workspace, {});
    const Rectangle<float> content = dock.content;
    REQUIRE(content == workspace);
    REQUIRE(dock.leftShelf.getBottom() == Catch::Approx(
            workspace.getBottom()));

    GraphNodeFactory factory;
    const Node trimesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    const Rectangle<float> editor = NodeCanvasEditorCoordinator::boundsFor(&trimesh, content);
    REQUIRE(content.contains(editor));
    REQUIRE(editor.getBottom() <= content.getBottom());
    REQUIRE(editor.getCentre() == content.getCentre());
    REQUIRE(editor.getWidth() == Catch::Approx(content.getWidth() * 0.86f));
    REQUIRE(editor.getHeight() == Catch::Approx(content.getHeight() * 0.82f));

    REQUIRE(WorkspaceDock::layout(workspace, { true }).content == workspace);
}

TEST_CASE("Guide shelf occupies the left side without a Spy tray",
        "[cycle-v2][canvas][guide-dock]") {
    const Rectangle<float> workspace { 0.f, 0.f, 1000.f, 700.f };
    WorkspaceDockState state;
    const WorkspaceDockLayout balanced = WorkspaceDock::layout(workspace, state);

    REQUIRE(balanced.content == workspace);
    REQUIRE(balanced.leftShelf.getY() == workspace.getY() + CanvasChromeMetrics::sidebarTabHeight);
    REQUIRE(balanced.leftShelf.getX() == workspace.getX());
    REQUIRE(balanced.leftShelf.getWidth() == Catch::Approx(274.f));
    REQUIRE(balanced.leftShelf.getHeight() > WorkspaceDock::guideTileHeight);

    const auto first = WorkspaceDock::guideTileBounds(balanced.leftShelf, 0, 0.f);
    const auto second = WorkspaceDock::guideTileBounds(balanced.leftShelf, 1, 0.f);
    REQUIRE(first.getY() < second.getY());
    REQUIRE(first.getWidth() > first.getHeight());
    REQUIRE(first.getRight() == second.getRight());
    REQUIRE(first.getBottom() + WorkspaceDock::tileGap == second.getY());

    state.leftMinimized = true;
    const WorkspaceDockLayout leftDrawer = WorkspaceDock::layout(workspace, state);
    REQUIRE(leftDrawer.leftShelf.getWidth() == Catch::Approx(WorkspaceDock::drawerWidth));
    state.leftMinimized = false;

    const Rectangle<float> smallWorkspace { 0.f, 0.f, 360.f, 400.f };
    const WorkspaceDockLayout small = WorkspaceDock::layout(smallWorkspace, state);
    REQUIRE(small.content == smallWorkspace);

    const Rectangle<float> narrowWorkspace { 0.f, 0.f, 800.f, 600.f };
    const WorkspaceDockLayout narrow = WorkspaceDock::layout(narrowWorkspace, state);
    REQUIRE(narrow.leftShelf.getHeight()
            >= WorkspaceDock::guideTopInset + WorkspaceDock::guideTileHeight);

    GraphNodeFactory factory;
    const Node trimesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    for (const WorkspaceDockLayout& layout : { balanced, narrow }) {
        const Rectangle<float> available = WorkspaceDock::editorAvailableBounds(layout);
        const Rectangle<float> editor = NodeCanvasEditorCoordinator::boundsFor(&trimesh, available);
        REQUIRE(available.contains(editor));
        REQUIRE_FALSE(editor.intersects(layout.leftShelf));
    }
    REQUIRE(WorkspaceDock::editorAvailableBounds(balanced).getX()
            > balanced.leftShelf.getRight());
}

TEST_CASE("Workspace dock keyboard traversal exposes every visible action",
        "[cycle-v2][canvas][guide-dock][keyboard]") {
    WorkspaceDockKeyboardModel model;
    model.guideIds = { "guide1", "guide2" };

    const auto order = WorkspaceDockKeyboardNavigation::focusOrder(model);
    REQUIRE(order.front().target == WorkspaceDockFocusTarget::GuideMinimize);
    REQUIRE(std::count(order.begin(), order.end(), WorkspaceDockFocus {
            WorkspaceDockFocusTarget::GuideTile, "guide1" }) == 1);
    REQUIRE(order.size() == 4);

    WorkspaceDockFocus focus;
    REQUIRE(WorkspaceDockKeyboardNavigation::moveFocus(
            KeyPress(KeyPress::tabKey), model, focus));
    REQUIRE(focus.target == WorkspaceDockFocusTarget::GuideMinimize);
    REQUIRE(WorkspaceDockKeyboardNavigation::moveFocus(
            KeyPress(KeyPress::tabKey, ModifierKeys::shiftModifier, 0), model, focus));
    REQUIRE(focus == order.back());

    focus = { WorkspaceDockFocusTarget::GuideTile, "guide1" };
    REQUIRE(WorkspaceDockKeyboardNavigation::moveFocus(
            KeyPress(KeyPress::downKey), model, focus));
    REQUIRE(focus.itemId == "guide2");
    REQUIRE(WorkspaceDockKeyboardNavigation::moveFocus(
            KeyPress(KeyPress::tabKey), model, focus));
    REQUIRE(focus.target == WorkspaceDockFocusTarget::GuideMinimize);

    model.guidesMinimized = true;
    const auto minimizedOrder = WorkspaceDockKeyboardNavigation::focusOrder(model);
    REQUIRE(minimizedOrder.size() == 1);
    REQUIRE(minimizedOrder.front().target == WorkspaceDockFocusTarget::GuideDrawer);
}

TEST_CASE("Workspace dock reveals keyboard-focused overflow tiles",
        "[cycle-v2][canvas][guide-dock][keyboard]") {
    const float maximumOffset = 900.f;
    REQUIRE(WorkspaceDock::offsetToRevealGuideTile(420.f, maximumOffset, 300.f, 0)
            == Catch::Approx(0.f));
    REQUIRE(WorkspaceDock::offsetToRevealGuideTile(0.f, maximumOffset, 300.f, 5) > 0.f);
}

TEST_CASE("Guide shelf keeps actions in the footer and exposes per-tile deletion",
        "[cycle-v2][canvas][guide-dock][interaction]") {
    NodeGraph graph;
    GuideCurveResource guide;
    guide.id = "guide1";
    REQUIRE(graph.addGuideCurve(std::move(guide)));

    const Rectangle<float> workspace { 0.f, 0.f, 1200.f, 800.f };
    SignalProbeCanvasState dockState;
    GuideCurveShelfState guideState;
    const Rectangle<float> shelf = GuideCurveShelf::boundsFor(
            workspace, dockState, guideState);
    const Rectangle<float> add = GuideCurveShelf::addButtonBounds(
            workspace, dockState, guideState);
    const Rectangle<float> minimize = GuideCurveShelf::minimizeButtonBounds(
            workspace, dockState, guideState);
    const Rectangle<float> tile = GuideCurveShelf::tileBoundsFor(
            workspace, dockState, guideState, 0);
    const Rectangle<float> remove = GuideCurveShelf::deleteButtonBoundsFor(
            workspace, dockState, guideState, 0);

    REQUIRE(add.getY() > tile.getY());
    REQUIRE(add.getWidth() > minimize.getWidth());
    REQUIRE_FALSE(add.intersects(minimize));
    REQUIRE(shelf.contains(add));
    REQUIRE(tile.contains(remove));
    REQUIRE(remove.getCentreX() > tile.getCentreX());
    REQUIRE(remove.getCentreY() < tile.getCentreY());
    REQUIRE(GuideCurveShelf::guideDeleteAt(
            remove.getCentre(), graph, workspace, dockState, guideState) == "guide1");
    REQUIRE(GuideCurveShelf::guideDeleteAt(
            tile.getCentre(), graph, workspace, dockState, guideState).isEmpty());
    guideState.hiddenBySidebar = true;
    REQUIRE(GuideCurveShelf::guideAt(
            tile.getCentre(), graph, workspace, dockState, guideState).isEmpty());
}

TEST_CASE("Guide relationship selection highlights without drawing a persistent tether",
        "[cycle-v2][canvas][guide-dock][relationship]") {
    GuideCurveShelfState state;
    state.selectedGuideId = "guide1";

    REQUIRE(GuideRelationshipPresentation::highlightGuideId(state) == "guide1");
    REQUIRE(GuideRelationshipPresentation::tetherGuideId(state).isEmpty());

    state.hoveredGuideId = "guide2";
    REQUIRE(GuideRelationshipPresentation::highlightGuideId(state) == "guide2");
    REQUIRE(GuideRelationshipPresentation::tetherGuideId(state) == "guide2");

    state.hiddenBySidebar = true;
    REQUIRE(GuideRelationshipPresentation::highlightGuideId(state).isEmpty());
    REQUIRE(GuideRelationshipPresentation::tetherGuideId(state).isEmpty());
}

TEST_CASE("Expanded Trimesh editor occludes intersecting workspace sidebar content",
        "[cycle-v2][canvas][editor][sidebar][regression]") {
    const Rectangle<float> workspace { 0.f, 0.f, 1200.f, 800.f };
    const Rectangle<float> sidebar = GuideCurveShelf::guideWorkspace(
            workspace, false);
    const Node mesh = GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh,
            "mesh",
            { 440.f, 260.f });
    const Rectangle<float> editor = NodeCanvasEditorCoordinator::boundsFor(
            &mesh, workspace);

    REQUIRE(editor.intersects(sidebar));
    REQUIRE_FALSE(WorkspaceDock::isOverlayComponentVisible(sidebar, editor));
    REQUIRE(WorkspaceDock::isOverlayComponentVisible(sidebar, {}));
    REQUIRE(WorkspaceDock::isOverlayComponentVisible(
            sidebar,
            editor.translated(-workspace.getWidth(), 0.f)));
}

TEST_CASE("Canvas status gives hover help precedence over the last edit",
        "[cycle-v2][canvas][status]") {
    REQUIRE(NodeCanvasPresentation::canvasStatusText("Node added", {}) == "Node added");
    REQUIRE(NodeCanvasPresentation::canvasStatusText(
            "Node added",
            "Time signal from Oscillator to Output.")
            == "Time signal from Oscillator to Output.");
}

TEST_CASE("Control hover help uses the console across descendants and clears on departure",
        "[cycle-v2][canvas][status][regression]") {
    ScopedJuceInitialiser_GUI juce;
    Component workspace;
    Component editor;
    TextButton control;
    Label child;
    TextButton otherWindow;
    workspace.addChildComponent(editor);
    editor.addChildComponent(control);
    control.addChildComponent(child);
    control.setTooltip("Preview modulation wheel");
    otherWindow.setTooltip("Unrelated window");

    const auto text = [&](Component* target) {
        return NodeCanvasPresentation::canvasStatusText("Ready",
                NodeCanvasPresentation::controlHelpText(target, workspace));
    };
    REQUIRE(text(&control) == "Preview modulation wheel");
    REQUIRE(text(&child) == "Preview modulation wheel");
    child.setTooltip("Modulation: 64 / 127");
    REQUIRE(text(&child) == "Modulation: 64 / 127");
    child.setTooltip("Modulation: 96 / 127");
    REQUIRE(text(&child) == "Modulation: 96 / 127");
    REQUIRE(text(&editor) == "Ready");
    REQUIRE(text(&otherWindow) == "Ready");
    REQUIRE(text(nullptr) == "Ready");

    PropertySegmentedSelector selector({
            { "A", "a", "option.a", "Select A", {} },
            { "B", "b", "option.b", "Select B", {} }
    });
    editor.addChildComponent(selector);
    String context = "Current axes: Red";
    selector.setHoverMessageProvider([&](const String& option) {
        return context + " / " + option;
    });
    REQUIRE(text(selector.findChildWithID("option.b")) == "Current axes: Red / b");
    context = "Current axes: Blue";
    REQUIRE(text(selector.findChildWithID("option.b")) == "Current axes: Blue / b");
    selector.setHoverMessageProvider({});
    REQUIRE(text(selector.findChildWithID("option.b")) == "Select B");
}

TEST_CASE("Guide relationship tethers reach every visible unique target behind editors",
        "[cycle-v2][canvas][guide-dock][relationship][occlusion]") {
    NodeGraph graph;
    Node firstTarget;
    firstTarget.id = "mesh1";
    firstTarget.bounds = { 310.f, 20.f, 70.f, 60.f };
    graph.addNode(std::move(firstTarget));
    Node secondTarget;
    secondTarget.id = "mesh2";
    secondTarget.bounds = { 10.f, 20.f, 70.f, 60.f };
    graph.addNode(std::move(secondTarget));
    GuideCurveResource guide;
    guide.id = "guide1";
    guide.shelfOrder = 4;
    REQUIRE(graph.addGuideCurve(std::move(guide)));
    REQUIRE(graph.assignGuideCurve({
            "guide1",
            "mesh1",
            { 0, GuideCurveField::Time }
    }));
    REQUIRE(graph.assignGuideCurve({
            "guide1",
            "mesh1",
            { 0, GuideCurveField::Red }
    }));
    REQUIRE(graph.assignGuideCurve({
            "guide1",
            "mesh2",
            { 0, GuideCurveField::Time }
    }));
    REQUIRE(graph.guideTargetNodeIds("guide1").size() == 2);

    GraphPresentationSnapshot snapshot;
    GraphPresentationFacts facts(graph, snapshot);
    NodeCanvasViewport viewport;
    viewport.setBounds({ 0.f, 0.f, 1000.f, 700.f });
    viewport.setTransform({}, 1.f);
    NodePalette palette;
    GuideCurveShelfState guideState;
    guideState.hoveredGuideId = "guide1";
    SignalProbeCanvasState dockState;
    const Rectangle<float> editorOcclusion { 100.f, 90.f, 200.f, 100.f };
    NodeCanvasPresentationFrame frame {
            graph,
            snapshot,
            facts,
            viewport,
            palette,
            { 0.f, 0.f, 1000.f, 700.f },
            editorOcclusion,
            {},
            {},
            {},
            {},
            std::nullopt,
            {},
            0,
            0,
            -1,
            -1,
            true,
            false,
            { 0.f, 0.f, 1000.f, 700.f },
            guideState,
            dockState,
            {},
            {},
            {}
    };

    Image image(Image::ARGB, 1000, 700, true);
    Graphics graphics(image);
    GuideRelationshipPresentation::paintTether(graphics, frame);

    int visiblePixels = 0;
    int occludedPixels = 0;
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            if (image.getPixelAt(x, y).getAlpha() == 0) {
                continue;
            }
            if (editorOcclusion.contains((float) x, (float) y)) {
                ++occludedPixels;
            } else {
                ++visiblePixels;
            }
        }
    }
    REQUIRE(visiblePixels > 0);
    REQUIRE(occludedPixels == 0);

    const auto alphaCount = [&image](Rectangle<int> bounds) {
        int count = 0;
        for (int y = bounds.getY(); y < bounds.getBottom(); ++y) {
            for (int x = bounds.getX(); x < bounds.getRight(); ++x) {
                if (image.getPixelAt(x, y).getAlpha() > 0) {
                    ++count;
                }
            }
        }
        return count;
    };
    REQUIRE(alphaCount({ 304, 44, 12, 12 }) > 0);
    REQUIRE(alphaCount({ 4, 44, 12, 12 }) > 0);
    const auto dock = WorkspaceDock::layout(
            frame.workspaceBounds, { guideState.minimized });
    const auto guideTile = GuideCurveShelf::tileBoundsFor(
            frame.workspaceBounds,
            dockState,
            guideState,
            0);
    GuideRelationshipPresentation::paintTetherTerminal(graphics, frame);
    const Point<int> terminal {
            roundToInt(dock.leftShelf.getRight()),
            roundToInt(guideTile.getCentreY())
    };
    REQUIRE(alphaCount(Rectangle<int>(12, 12).withCentre(terminal)) > 0);

    frame.canvasOcclusion = { 0.f, 10.f, 400.f, 80.f };
    image.clear(image.getBounds(), Colours::transparentBlack);
    GuideRelationshipPresentation::paintTether(graphics, frame);
    REQUIRE(imageChecksum(image) == imageChecksum(
            Image(Image::ARGB, image.getWidth(), image.getHeight(), true)));
}

TEST_CASE("Signal probe pitch periods and detail panel layout stay stable",
        "[cycle-v2][canvas][probe][detail]") {
    REQUIRE(GraphPreviewExecutor::periodRowsForMidiNote(48) == 512);
    REQUIRE(GraphPreviewExecutor::periodRowsForMidiNote(60) == 256);
    REQUIRE(GraphPreviewExecutor::periodRowsForMidiNote(72) == 128);
    REQUIRE(GraphPreviewExecutor::periodRowsForMidiNote(36) == 1024);

    const Rectangle<float> content { 0.f, 0.f, 1200.f, 610.f };
    const Rectangle<float> detail = SignalProbeDetailView::boundsFor(content);
    const Rectangle<float> plot = SignalProbeDetailView::plotBounds(detail);
    REQUIRE(content.contains(detail));
    REQUIRE(detail.getWidth() > 700.f);
    REQUIRE(detail.getHeight() > 400.f);
    REQUIRE(plot.getY() == detail.getY() + 76.f);
    REQUIRE(plot.getBottom() == detail.getBottom() - 14.f);
    REQUIRE_FALSE(SignalProbeDetailView::dismissesOnClick(
            detail, detail.getCentre(), 1));
    REQUIRE(SignalProbeDetailView::dismissesOnClick(
            detail, detail.getCentre(), 2));
    REQUIRE_FALSE(SignalProbeDetailView::dismissesOnClick(
            detail, detail.getBottomRight() + Point<float>(1.f, 1.f), 2));
}

TEST_CASE("Spy envelope annotations shade the held and release regions distinctly",
        "[cycle-v2][canvas][probe][detail][icons]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;
    Image sheet(Image::ARGB, 440, 160, true);
    Graphics graphics(sheet);
    graphics.fillAll(Colour(0xff11171d));
    int column = 0;
    for (const auto* source : { UiIconData::spyEnvelopeNormal, UiIconData::spyEnvelopeRelease }) {
        const auto xml = parseXML(source);
        REQUIRE(xml != nullptr);
        const auto icon = Drawable::createFromSVG(*xml);
        REQUIRE(icon != nullptr);
        Image native(Image::ARGB, 36, 24, true);
        Graphics nativeGraphics(native);
        icon->drawWithin(nativeGraphics, native.getBounds().toFloat(), RectanglePlacement::centred, 1.f);
        const Colour shade(0xff344e65);
        REQUIRE((native.getPixelAt(11, 16) == shade) == (column == 0));
        REQUIRE((native.getPixelAt(26, 19) == shade) == (column == 1));
        graphics.setColour(Colours::white);
        graphics.drawText(column == 0 ? "Normal" : "Release", column * 220 + 12, 4, 160, 24,
                Justification::centredLeft);
        graphics.drawImageAt(native, column * 220 + 12, 38);
        icon->drawWithin(graphics, Rectangle<float>((float) column * 220.f + 62.f, 38.f, 144.f, 96.f),
                RectanglePlacement::centred, 1.f);
        ++column;
    }
    const String reviewPath = SystemStats::getEnvironmentVariable("CYCLE_SPY_ICON_REVIEW_PATH", {});
    if (reviewPath.isNotEmpty()) {
        FileOutputStream stream { File(reviewPath) };
        REQUIRE(stream.openedOk());
        REQUIRE(PNGImageFormat().writeImageToStream(sheet, stream));
    }
}

TEST_CASE("Signal probe detail resolves the attached Voice Context key value",
        "[cycle-v2][canvas][probe][detail]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    Node triple = factory.createNode(NodeKind::ModulationTriple, "triple", {});
    for (auto& parameter : triple.parameters) {
        if (parameter.id == "redConstant") {
            parameter.value = String(Arithmetic::getUnitValueForGraphicNote(
                    72,
                    {
                            Constants::LowestMidiNote,
                            Constants::HighestMidiNote
                    }), 9);
        }
    }
    graph.addNode(std::move(triple));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", {}));
    graph.addEdge({
            "triple", "modulation", "voice", "modulation",
            PortDomain::VoiceControlSignal, ConnectionKind::ConfigurationAttachment,
            AttachmentType::ModulationTriple
    });
    graph.addEdge({
            "voice", "context", "mesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "mesh", "out", "fft", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 2, 0.5f).succeeded());

    REQUIRE(GraphPresentationModel::auditionMidiNoteForProbe(
            graph,
            graph.getSignalProbes().front().id) == 72);

    GraphPresentationModel presentation;
    REQUIRE(presentation.refresh(graph, 1));
    REQUIRE(presentation.previewResult().probes.front().connected);
    REQUIRE(presentation.previewResult().probes.front().frequencyMidiNote == 72);

    const String c3Key(Arithmetic::getUnitValueForGraphicNote(
            48,
            {
                    Constants::LowestMidiNote,
                    Constants::HighestMidiNote
            }), 9);
    const GraphEditResult pitchEdit = GraphNodeStateEditor().setNodeParameter(
            graph,
            "triple",
            "redConstant",
            "Red",
            c3Key);
    REQUIRE(pitchEdit.succeeded());
    REQUIRE(presentation.refresh(graph, 2, pitchEdit.changes));
    REQUIRE(presentation.previewResult().probes.front().frequencyMidiNote == 48);
}

TEST_CASE("Signal probe preview pitch defaults to C3 without a Modulation Triple",
        "[cycle-v2][canvas][probe][detail][spectral]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({
            "voice", "context", "wave", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "wave", "out", "out", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 1, 0.5f).succeeded());

    REQUIRE(GraphPresentationModel::auditionMidiNoteForProbe(
            graph,
            graph.getSignalProbes().front().id) == 48);
}

TEST_CASE("Preview pitch context follows the Modulation Triple key-scale axis",
        "[cycle-v2][canvas][preview][key-scale]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    Node triple = factory.createNode(NodeKind::ModulationTriple, "triple", {});
    graph.addNode(std::move(triple));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addEdge({
            "triple", "modulation", "voice", "modulation",
            PortDomain::VoiceControlSignal, ConnectionKind::ConfigurationAttachment,
            AttachmentType::ModulationTriple
    });
    graph.addEdge({
            "voice", "context", "mesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });

    const int existingPreviewNote = Arithmetic::getGraphicNoteForValue(
            0.5f,
            {
                    Constants::LowestMidiNote,
                    Constants::HighestMidiNote
            });
    PreviewPitchContext context = PreviewPitchResolver::contextForNode(graph, "mesh");
    REQUIRE(context.midiNote == existingPreviewNote);
    REQUIRE(context.keyScaleAxis == "red");
    context = PreviewPitchResolver::contextForNodeAtPreviewNote(graph, "mesh", 72);
    REQUIRE(context.midiNote == 72);
    REQUIRE(context.keyScaleAxis == "red");

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "triple",
            "redSource",
            "Red Source",
            "modWheel").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "triple",
            "yellowSource",
            "Yellow Source",
            "keyScale").succeeded());

    context = PreviewPitchResolver::contextForNode(graph, "mesh");
    REQUIRE(context.midiNote == existingPreviewNote);
    REQUIRE(context.keyScaleAxis == "yellow");
    context = PreviewPitchResolver::contextForNodeAtPreviewNote(graph, "mesh", 36);
    REQUIRE(context.midiNote == 36);
    REQUIRE(context.keyScaleAxis == "yellow");
}

TEST_CASE("Trimesh preview uses the sole implicit Voice Context's key scale",
        "[cycle-v2][canvas][preview][key-scale]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationTriple, "triple", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addEdge({
            "triple", "modulation", "voice", "modulation",
            PortDomain::VoiceControlSignal, ConnectionKind::ConfigurationAttachment,
            AttachmentType::ModulationTriple
    });

    const PreviewPitchContext context =
            PreviewPitchResolver::contextForNodeAtPreviewNote(graph, "mesh", 72);
    REQUIRE(context.midiNote == 72);
    REQUIRE(context.keyScaleAxis == "red");

    graph.addNode(factory.createNode(NodeKind::VoiceContext, "otherVoice", {}));
    REQUIRE(PreviewPitchResolver::contextForNode(graph, "mesh").keyScaleAxis.isEmpty());
}

TEST_CASE("Trimesh preview pitch lookup reuses publication context",
        "[cache][canvas][cycle-v2][performance][preview]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationTriple, "triple", {}));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addEdge({
            "triple", "modulation", "voice", "modulation",
            PortDomain::VoiceControlSignal, ConnectionKind::ConfigurationAttachment,
            AttachmentType::ModulationTriple
    });
    for (int index = 0; index < 64; ++index) {
        graph.addNode(factory.createNode(
                NodeKind::Add,
                "unrelated-" + String(index),
                {}));
    }

    PreviewPitchContextIndex contexts;
    contexts.rebuild(graph);
    const size_t resolutionsAfterPublication = contexts.graphResolutionCount();
    REQUIRE(resolutionsAfterPublication == 1);
    PreviewPitchContext context;
    for (int index = 0; index < 100; ++index) {
        context = contexts.contextForNodeAtPreviewNote("mesh", 72);
    }
    REQUIRE(context.midiNote == 72);
    REQUIRE(context.keyScaleAxis == "red");
    REQUIRE(contexts.graphResolutionCount() == resolutionsAfterPublication);

    const GraphEditResult sourceEdit = GraphNodeStateEditor().setNodeParameter(
            graph,
            "triple",
            "redSource",
            "Red Source",
            "modWheel");
    REQUIRE(sourceEdit.succeeded());
    const GraphEditResult keyScaleEdit = GraphNodeStateEditor().setNodeParameter(
            graph,
            "triple",
            "yellowSource",
            "Yellow Source",
            "keyScale");
    REQUIRE(keyScaleEdit.succeeded());
    GraphChangeSet changes = sourceEdit.changes;
    changes.nodeIds.insert(
            changes.nodeIds.end(),
            keyScaleEdit.changes.nodeIds.begin(),
            keyScaleEdit.changes.nodeIds.end());
    contexts.applyParameterChanges(graph, changes.nodeIds, changes.topologyChanged);

    const PreviewPitchContext changed =
            contexts.contextForNodeAtPreviewNote("mesh", 36);
    REQUIRE(changed.midiNote == 36);
    REQUIRE(changed.keyScaleAxis == "yellow");
    REQUIRE(contexts.graphResolutionCount() == resolutionsAfterPublication);
    REQUIRE(contexts.parameterRefreshCount() == 1);
}

TEST_CASE("Signal probe detail capture lazily reruns the addressed traversal at full resolution",
        "[cycle-v2][canvas][probe][detail]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    Node triple = factory.createNode(NodeKind::ModulationTriple, "triple", {});
    for (auto& parameter : triple.parameters) {
        if (parameter.id == "redConstant") {
            parameter.value = String(Arithmetic::getUnitValueForGraphicNote(
                    24,
                    {
                            Constants::LowestMidiNote,
                            Constants::HighestMidiNote
                    }), 9);
        }
    }
    graph.addNode(std::move(triple));
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    Node meshNode = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    auto mesh = TrimeshMeshFactory::createDefaultMesh("ProbePeriodMesh");
    REQUIRE(mesh != nullptr);
    meshNode.model = TrimeshNodeModelState::copyOf(*mesh, 2);
    mesh->destroy();
    graph.addNode(std::move(meshNode));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", { 400.f, 0.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", { 800.f, 0.f }));
    graph.addEdge({
            "triple", "modulation", "voice", "modulation",
            PortDomain::VoiceControlSignal, ConnectionKind::ConfigurationAttachment,
            AttachmentType::ModulationTriple
    });
    graph.addEdge({
            "voice", "context", "mesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "mesh", "out", "fft", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "mesh", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 2, 0.5f).succeeded());

    GraphPresentationModel presentation;
    REQUIRE(presentation.refresh(graph, 1));
    REQUIRE(presentation.previewResult().probes.size() == 1);
    const GraphPreviewResult::SignalProbePreview compactBefore =
            presentation.previewResult().probes.front();
    REQUIRE(presentation.previewMidiNote() == 24);
    REQUIRE(compactBefore.gridColumns == 256);
    REQUIRE(compactBefore.gridRows == 512);
    REQUIRE(compactBefore.values.size() == 256 * 512);
    const size_t previewNoteResolution = GraphPreviewExecutor::periodRowsForMidiNote(24);
    const auto previewNoteDetail = presentation.captureProbePreview(
            graph,
            graph.getSignalProbes().front().id,
            previewNoteResolution,
            24);
    REQUIRE(previewNoteResolution == 2048);
    REQUIRE(previewNoteDetail.has_value());
    REQUIRE(previewNoteDetail->gridColumns == 512);
    REQUIRE(previewNoteDetail->gridRows == 512);
    double meanDifference {};
    for (size_t column = 0; column < compactBefore.gridColumns; ++column) {
        const size_t detailColumn = (size_t) std::round(
                (double) column * (double) (previewNoteDetail->gridColumns - 1)
                / (double) (compactBefore.gridColumns - 1));
        for (size_t row = 0; row < compactBefore.gridRows; ++row) {
            meanDifference += std::abs(
                    compactBefore.values[column * compactBefore.gridRows + row]
                    - previewNoteDetail->values[
                            detailColumn * previewNoteDetail->gridRows + row]);
        }
    }
    meanDifference /= (double) compactBefore.values.size();
    REQUIRE(meanDifference < 0.02);
    const size_t resolution = GraphPreviewExecutor::periodRowsForMidiNote(72);
    const auto detail = presentation.captureProbePreview(
            graph,
            graph.getSignalProbes().front().id,
            resolution,
            72);
    const auto defaultOutputDetail = presentation.captureProbePreview(
            graph,
            DefaultOutputProbeResolver::probeId,
            resolution,
            72);

    REQUIRE(detail.has_value());
    REQUIRE(detail->connected);
    REQUIRE(detail->gridColumns == 512);
    REQUIRE(detail->gridRows == resolution);
    REQUIRE(detail->values.size() == detail->gridColumns * resolution);
    REQUIRE(defaultOutputDetail.has_value());
    REQUIRE(defaultOutputDetail->connected);
    REQUIRE(defaultOutputDetail->probeId == DefaultOutputProbeResolver::probeId);
    REQUIRE(defaultOutputDetail->gridColumns == 512);

    const size_t lowNoteResolution = GraphPreviewExecutor::periodRowsForMidiNote(36);
    const auto lowNoteDetail = presentation.captureProbePreview(
            graph,
            graph.getSignalProbes().front().id,
            lowNoteResolution,
            36);
    REQUIRE(lowNoteResolution == 1024);
    REQUIRE(lowNoteDetail.has_value());
    REQUIRE(lowNoteDetail->gridColumns == 512);
    REQUIRE(lowNoteDetail->gridRows == 512);
    REQUIRE(lowNoteDetail->values.size() == 512 * 512);

    const GraphPreviewResult::SignalProbePreview& compactAfter =
            presentation.previewResult().probes.front();
    REQUIRE(compactAfter.gridColumns == compactBefore.gridColumns);
    REQUIRE(compactAfter.gridRows == compactBefore.gridRows);
    REQUIRE(compactAfter.values == compactBefore.values);

    REQUIRE(presentation.refreshPreviewMidiNote(graph, 1, 72));
    const auto& highNoteCompact = presentation.previewResult().probes.front();
    const size_t highNoteFrames = GraphPreviewExecutor::sourceFrameCountForMidiNote(72);
    const auto highNoteDetail = presentation.captureProbePreview(
            graph,
            graph.getSignalProbes().front().id,
            highNoteFrames,
            72);
    REQUIRE(highNoteFrames == 512);
    REQUIRE(highNoteCompact.gridRows == 512);
    REQUIRE(highNoteDetail.has_value());
    REQUIRE(highNoteDetail->gridColumns == 512);
    REQUIRE(highNoteDetail->gridRows == highNoteCompact.gridRows);

    double highNoteDifference {};
    for (size_t column = 0; column < highNoteCompact.gridColumns; ++column) {
        const size_t detailColumn = (size_t) std::round(
                (double) column * (double) (highNoteDetail->gridColumns - 1)
                / (double) (highNoteCompact.gridColumns - 1));
        for (size_t row = 0; row < highNoteCompact.gridRows; ++row) {
            highNoteDifference += std::abs(
                    highNoteCompact.values[column * highNoteCompact.gridRows + row]
                    - highNoteDetail->values[
                            detailColumn * highNoteDetail->gridRows + row]);
        }
    }
    highNoteDifference /= (double) highNoteCompact.values.size();
    REQUIRE(highNoteDifference < 0.02);
}

TEST_CASE("Compact spectral probes retain the shared high-resolution traversal",
        "[cycle-v2][canvas][probe][compact][spectral][regression]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", {}));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({
            "voice", "context", "mesh", "context",
            PortDomain::DomainContext, ConnectionKind::Signal
    });
    graph.addEdge({
            "mesh", "out", "fft", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "fft", "mag", "ifft", "mag",
            PortDomain::SpectralMagnitudeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "fft", "phase", "ifft", "phase",
            PortDomain::SpectralPhaseSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "ifft", "time", "out", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addSignalProbe({
            "magnitudeProbe",
            "fft",
            "mag",
            "ifft",
            "mag",
            "Magnitude",
            0.5f,
            0
    });

    GraphPresentationModel presentation;
    REQUIRE(presentation.refresh(graph, 1));
    REQUIRE(presentation.previewResult().probes.size() == 1);
    const auto& compact = presentation.previewResult().probes.front();
    REQUIRE(compact.connected);
    REQUIRE(compact.gridColumns == 256);
    REQUIRE(compact.gridRows == 257);
    REQUIRE(compact.values.size() == 256 * 257);
}

TEST_CASE("Signal probes inherit spectral mesh render semantics",
        "[cycle-v2][canvas][probe][spectral]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    Node layer = factory.createNode(NodeKind::SpectralLayer, "layer", {});
    Node mesh = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    mesh.parameters = {
            { "signalType", "Signal Type", "spectralMagnitude" },
            { "polarity", "Polarity", "bipolar" }
    };

    graph.addNode(std::move(mesh));
    graph.addNode(std::move(layer));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", {}));
    graph.addEdge({
            "mesh", "out", "layer", "in",
            PortDomain::ControlSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "layer", "out", "ifft", "mag",
            PortDomain::ControlSignal, ConnectionKind::Signal
    });
    REQUIRE(GraphEditor().toggleSignalProbe(graph, 1, 0.5f).succeeded());

    GraphPresentationSnapshot snapshot;
    GraphPresentationFacts facts(graph, snapshot);
    const SignalProbe& probe = graph.getSignalProbes().front();
    const NodeRenderSemantic semantic = facts.renderSemanticForNodeOutput(
            graph, probe.sourceNodeId, probe.sourcePortId);
    REQUIRE(semantic.domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(semantic.scalePolicy == RenderScalePolicy::Bipolar);
    REQUIRE(semantic.role == RenderSemanticRole::SpectralMagnitudeBipolar);
}

}

TEST_CASE("Spectral preview excludes DC and preserves low harmonic detail",
        "[cycle-v2][canvas][preview][spectral]") {
    constexpr size_t columns = 2;
    constexpr size_t rows = 65;
    std::vector<float> withDc(columns * rows);
    std::vector<float> withoutDc(columns * rows);

    for (size_t column = 0; column < columns; ++column) {
        withDc[column * rows] = 1000.f;

        for (size_t harmonic = 1; harmonic < rows; ++harmonic) {
            const float magnitude = 1.f / (float) harmonic;
            withDc[column * rows + harmonic] = magnitude;
            withoutDc[column * rows + harmonic] = magnitude;
        }
    }

    const auto profile = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);
    const auto mappedWithDc = profile.mapSpectrum2DGridToDisplay(
            withDc,
            columns,
            rows);
    const auto mappedWithoutDc = profile.mapSpectrum2DGridToDisplay(
            withoutDc,
            columns,
            rows);

    REQUIRE(mappedWithDc == mappedWithoutDc);
    REQUIRE(mappedWithDc[0] > mappedWithDc[rows / 2]);
    REQUIRE(mappedWithDc[rows / 2] > mappedWithDc[rows - 1]);
    REQUIRE(mappedWithDc[rows / 8] > 0.1f);
}

TEST_CASE("Node palette resolves every authored node kind from its visible entry",
        "[cycle-v2][canvas][palette]") {
    NodePalette palette;

    for (int sectionIndex = 0; sectionIndex < palette.sectionCount(); ++sectionIndex) {
        const auto& section = palette.section(sectionIndex);
        REQUIRE(palette.activeSection() == -1);
        REQUIRE(String(section.title) != "Channel");

        for (int entryIndex = 0; entryIndex < section.entryCount; ++entryIndex) {
            NodeKind resolvedKind {};
            REQUIRE(palette.findKindAt(palette.entryBounds(sectionIndex, entryIndex).getCentre(), resolvedKind));
            REQUIRE(resolvedKind == section.entries[entryIndex].kind);
        }
    }
}

TEST_CASE("Every registered node kind has a parseable palette icon",
        "[cycle-v2][canvas][palette][icons]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;

    for (const auto& definition : NodeDefinitionRegistry::instance().definitions()) {
        INFO("Missing or invalid icon for node type " << definition.typeId);
        REQUIRE(NodePaletteEntryIconRenderer::hasIcon(definition.kind));
    }
}

TEST_CASE("Authored palette icons remain legible inside their production canvas",
        "[cycle-v2][canvas][palette][icons]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;
    const NodePalette palette;
    Image sheet(Image::RGB, 720, 540, true);
    Graphics sheetGraphics(sheet);
    sheetGraphics.fillAll(Colour(0xff171d24));
    int itemIndex {};
    for (int sectionIndex = 0; sectionIndex < palette.sectionCount(); ++sectionIndex) {
        const auto& section = palette.section(sectionIndex);
        for (int index = 0; index < section.entryCount; ++index) {
            const auto& entry = section.entries[index];
            INFO(entry.label);
            Image icon(Image::ARGB, 32, 32, true);
            Graphics graphics(icon);
            NodePaletteEntryIconRenderer::paint(graphics, entry.kind, { 0.f, 0.f, 32.f, 32.f }, false);
            Rectangle<int> occupied;
            int pixels {};
            bool monochrome = true;
            for (int y = 0; y < 32; ++y) {
                for (int x = 0; x < 32; ++x) {
                    const auto pixel = icon.getPixelAt(x, y);
                    if (pixel.getAlpha() > 64) {
                        monochrome = monochrome && pixel.getRed() == pixel.getGreen()
                                && pixel.getGreen() == pixel.getBlue();
                        occupied = occupied.getUnion({ x, y, 1, 1 });
                        ++pixels;
                    }
                }
            }
            REQUIRE(monochrome);
            REQUIRE(pixels > 35);
            REQUIRE(occupied.getWidth() >= 15);
            REQUIRE(occupied.getHeight() >= 12);
            REQUIRE(occupied.getWidth() <= 30);
            REQUIRE(occupied.getHeight() <= 30);
            const int x = (itemIndex % 6) * 120;
            const int y = (itemIndex / 6) * 180;
            NodePaletteEntryIconRenderer::paint(sheetGraphics, entry.kind,
                    { (float) x + 12.f, (float) y + 4.f, 96.f, 96.f }, false);
            sheetGraphics.drawImageAt(icon, x + 44, y + 106);
            sheetGraphics.setColour(Colours::white);
            sheetGraphics.setFont(FontOptions(12.f));
            sheetGraphics.drawText(String::fromUTF8(entry.label), x, y + 144, 120, 20, Justification::centred);
            ++itemIndex;
        }
    }
    const String reviewPath = SystemStats::getEnvironmentVariable("CYCLE_PALETTE_REVIEW_PATH", {});
    if (reviewPath.isNotEmpty()) {
        FileOutputStream stream { File(reviewPath) };
        REQUIRE(stream.openedOk());
        REQUIRE(PNGImageFormat().writeImageToStream(sheet, stream));
    }
}

TEST_CASE("Palette semantic colours appear only on hover without mutating the resting icon",
        "[cycle-v2][canvas][palette][icons]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;
    const auto render = [](bool hover) {
        Image image(Image::ARGB, 32, 32, true);
        Graphics graphics(image);
        NodePaletteEntryIconRenderer::paint(graphics, NodeKind::ModulationTriple,
                { 0.f, 0.f, 32.f, 32.f }, hover);
        return image;
    };
    const Image resting = render(false);
    const Image hovered = render(true);
    bool hasSemanticColour = false;
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            const auto pixel = hovered.getPixelAt(x, y);
            if (pixel.getAlpha() > 64 && pixel.getSaturation() > 0.3f) {
                hasSemanticColour = true;
            }
        }
    }
    REQUIRE(hasSemanticColour);
    REQUIRE(imageChecksum(resting) == imageChecksum(render(false)));
}

TEST_CASE("Ignore Scratch is a compact single-output utility",
        "[cycle-v2][canvas][voice-context][scratch]") {
    const Node node = GraphNodeFactory().createNode(
            NodeKind::ScratchDefaultOverride,
            "voiceTime",
            {});

    REQUIRE(node.bounds.getWidth() == Catch::Approx(174.f));
    REQUIRE(node.bounds.getHeight() == Catch::Approx(76.f));
    REQUIRE(node.inputs.empty());
    REQUIRE(node.outputs.size() == 1);
    REQUIRE(node.outputs.front().side == PortSide::Right);
    REQUIRE(node.outputs.front().connectionKind == ConnectionKind::ProcessingAttachment);
    REQUIRE(node.outputs.front().attachmentType == AttachmentType::ScratchEnvelope);
    REQUIRE(NodeCanvasScene::portWorldCentre(node, node.outputs.front()).getY()
            == Catch::Approx(58.f));
}

TEST_CASE("Curve controls render the shared semantic icons at production size",
        "[cycle-v2][canvas][icons][guide]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;
    for (const String semanticId : { "guideCurve", "componentCurve" }) {
        const bool component = semanticId == "componentCurve";
        Image rendered(Image::ARGB, component ? 32 : 30, component ? 20 : 17, true);
        const uint64_t blankChecksum = imageChecksum(rendered);
        Graphics graphics(rendered);

        REQUIRE(NodeIconRenderer::hasIcon(semanticId));
        NodeIconRenderer::paint(graphics, semanticId, rendered.getBounds().toFloat(), 0.82f);
        REQUIRE(imageChecksum(rendered) != blankChecksum);
    }
}

TEST_CASE("Effect enable actions share full and embedded header geometry",
        "[cycle-v2][canvas][effects][chrome]") {
    const Rectangle<int> fullEditor { 0, 0, 520, 520 };
    const auto full = fullEditorHeaderLayout(fullEditor, true);
    REQUIRE(full.enabled.getWidth() == 28);
    REQUIRE(full.enabled.getHeight() == 28);
    REQUIRE(full.enabled.getRight() + 8 == full.close.getX());
    REQUIRE(full.enabled.getCentreY() == full.close.getCentreY());
    REQUIRE(full.header.contains(full.enabled));

    const Rectangle<float> embeddedEditor { 0.f, 0.f, 900.f, 430.f };
    const auto embedded = embeddedEditorHeaderLayout(embeddedEditor, true);
    REQUIRE(embedded.enabled.getWidth() == Catch::Approx(28.f));
    REQUIRE(embedded.enabled.getHeight() == Catch::Approx(28.f));
    REQUIRE(embedded.enabled.getRight() + 8.f == Catch::Approx(embedded.close.getX()));
    REQUIRE(embedded.enabled.getCentreY() == Catch::Approx(embedded.close.getCentreY()));
    REQUIRE(embedded.header.contains(embedded.enabled));
}

TEST_CASE("Effect enable button has distinct native-size on and bypass states",
        "[cycle-v2][canvas][effects][chrome][icons]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;
    EffectEnableButton button;
    button.setBounds(0, 0, 28, 28);

    const auto render = [&button](bool enabled) {
        button.setToggleState(enabled, dontSendNotification);
        Image image(Image::ARGB, 28, 28, true);
        Graphics graphics(image);
        button.paintButton(graphics, false, false);
        return imageChecksum(image);
    };

    const uint64_t bypassed = render(false);
    const uint64_t enabled = render(true);
    REQUIRE(bypassed != imageChecksum(Image(Image::ARGB, 28, 28, true)));
    REQUIRE(enabled != bypassed);
    REQUIRE(button.getTooltip() == "Enable or bypass effect");
    REQUIRE(button.getWantsKeyboardFocus());

    button.setToggleState(false, dontSendNotification);
    REQUIRE(static_cast<Component&>(button).keyPressed(
            KeyPress(KeyPress::returnKey)));
    MessageManager::getInstance()->runDispatchLoopUntil(50);
    REQUIRE(button.getToggleState());
}

TEST_CASE("Every Envelope purpose has a parseable compact icon",
        "[cycle-v2][canvas][envelope][icons]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;

    Image blank(Image::ARGB, 24, 24, true);
    const uint64_t blankChecksum = imageChecksum(blank);
    std::set<uint64_t> checksums;

    for (const EnvelopePurpose purpose : kEnvelopePurposes) {
        INFO("Missing or invalid Envelope purpose icon for "
                << envelopePurposeToString(purpose));
        REQUIRE(EnvelopePurposeIconRenderer::hasIcon(purpose));

        Image rendered(Image::ARGB, 24, 24, true);
        Graphics graphics(rendered);
        EnvelopePurposeIconRenderer::paint(
                graphics,
                purpose,
                rendered.getBounds().toFloat());
        const uint64_t checksum = imageChecksum(rendered);
        REQUIRE(checksum != blankChecksum);
        REQUIRE(checksums.emplace(checksum).second);
    }
}

TEST_CASE("Envelope mode selector presents one contiguous highlighted choice",
        "[cycle-v2][canvas][envelope][icons][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    MessageManagerLock messageLock;
    REQUIRE(messageLock.lockWasGained());
    EnvelopePurposeSelector selector;
    selector.setBounds(0, 0, 148, 28);
    int changes {};
    selector.onChange = [&changes](EnvelopePurpose) {
        ++changes;
    };

    std::set<uint64_t> selectedChecksums;
    Rectangle<float> previous;
    for (const EnvelopePurpose purpose : kEnvelopePurposes) {
        selector.setPurpose(purpose, sendNotificationSync);
        REQUIRE(selector.purpose() == purpose);
        const auto bounds = selector.optionBounds(purpose);
        REQUIRE(bounds.getHeight() == Catch::Approx(28.f));
        if (!previous.isEmpty()) {
            REQUIRE(bounds.getX() == Catch::Approx(previous.getRight()));
        }
        previous = bounds;

        const Image rendered = selector.createComponentSnapshot(selector.getLocalBounds());
        REQUIRE(selectedChecksums.emplace(imageChecksum(rendered)).second);
    }

    REQUIRE(selector.getNumChildComponents() == 4);
    REQUIRE(changes == 3);
    selector.setPurpose(EnvelopePurpose::Scratch, sendNotificationSync);
    REQUIRE(changes == 3);
}

TEST_CASE("Node palette hover tracks direct entries without hiding other groups",
        "[cycle-v2][canvas][palette]") {
    NodePalette palette;
    const int sourceSection = 3;
    const int adjacentSection = 4;

    REQUIRE(palette.updateHover(palette.entryBounds(sourceSection, 0).getCentre()));
    REQUIRE_FALSE(palette.updateHover(palette.entryBounds(sourceSection, 0).getCentre()));
    REQUIRE(palette.activeSection() == sourceSection);
    REQUIRE(palette.updateHover(palette.entryBounds(sourceSection, 1).getCentre()));
    REQUIRE(palette.activeEntry() == 1);
    REQUIRE_FALSE(palette.updateHover(palette.entryBounds(sourceSection, 1).getCentre()));

    REQUIRE(palette.updateHover(palette.entryBounds(adjacentSection, 0).getCentre()));
    REQUIRE(palette.activeSection() == adjacentSection);

    REQUIRE(palette.updateHover({ 800.f, 700.f }));
    REQUIRE(palette.activeSection() == -1);
    REQUIRE_FALSE(palette.close());
    palette.setVisible(false);
    NodeKind kind {};
    REQUIRE_FALSE(palette.findKindAt(palette.entryBounds(0, 0).getCentre(), kind));
    REQUIRE(palette.pointerTargets().empty());
    palette.setVisible(true);
    REQUIRE(palette.findKindAt(palette.entryBounds(0, 0).getCentre(), kind));

}

TEST_CASE("Node palette has aligned ragged rows and three directly accessible FX rows",
        "[cycle-v2][canvas][palette]") {
    NodePalette palette;
    const auto first = palette.entryBounds(0, 0);
    for (int sectionIndex = 0; sectionIndex < palette.sectionCount(); ++sectionIndex) {
        const auto& section = palette.section(sectionIndex);
        const auto group = palette.groupBounds(sectionIndex);
        REQUIRE(group.getX() == first.getX());
        if (sectionIndex > 0) {
            REQUIRE(group.getY() - palette.groupBounds(sectionIndex - 1).getBottom()
                    == Catch::Approx(24.f));
        }
        for (int index = 0; index < section.entryCount; ++index) {
            const auto tile = palette.entryBounds(sectionIndex, index);
            REQUIRE(tile.getWidth() == Catch::Approx(83.f * 0.8f));
            REQUIRE(tile.getHeight() == Catch::Approx(78.f * 0.8f));
            REQUIRE(tile.getY() == Catch::Approx(group.getY() + 25.f + (index / 3) * 68.4f));
            if (index % 3 == 0) {
                REQUIRE(tile.getX() == first.getX());
            }
        }
    }
    const int fx = palette.sectionCount() - 1;
    REQUIRE(palette.section(fx).entryCount == 8);
    REQUIRE(palette.entryBounds(fx, 7).getBottom() == Catch::Approx(palette.groupBounds(fx).getBottom()));
    NodeKind kind {};
    REQUIRE(palette.findKindAt(palette.entryBounds(fx, 7).getCentre(), kind));
    REQUIRE(kind == NodeKind::Equalizer);
    const auto emptyCell = palette.entryBounds(4, 3).getCentre().translated(75.f, 0.f);
    REQUIRE_FALSE(palette.findKindAt(emptyCell, kind));
    REQUIRE(palette.findSectionAt(emptyCell) == -1);
}

TEST_CASE("Nodes palette scrolls within the sidebar and clamps on resize",
        "[cycle-v2][canvas][palette][guide-dock]") {
    NodePalette palette;
    for (const Rectangle<float> workspace : {
            Rectangle<float>(0.f, 0.f, 900.f, 600.f),
            Rectangle<float>(0.f, 0.f, 1000.f, 700.f),
            Rectangle<float>(40.f, 20.f, 1400.f, 900.f) }) {
        const auto dock = WorkspaceDock::layout(workspace, {});
        const auto browser = GuideCurveShelf::guideWorkspace(workspace);
        palette.setWorkspaceBounds(browser);
        REQUIRE(browser.getX() == workspace.getX());
        REQUIRE(palette.groupBounds(0).getCentreX() == Catch::Approx(browser.getCentreX()));
        if (workspace.getHeight() == 600.f) {
            REQUIRE(palette.viewportBounds().contains(palette.entryBounds(0, 0)));
        }
        if (workspace.getHeight() <= 700.f) {
            REQUIRE(palette.maximumScrollOffset() > 0.f);
            palette.setScrollOffset(palette.maximumScrollOffset());
            REQUIRE(palette.findSectionAt(palette.groupBounds(0).getTopLeft()) == -1);
            if (workspace.getHeight() == 600.f) {
                REQUIRE_FALSE(palette.viewportBounds().intersects(palette.entryBounds(0, 0)));
            }
        } else {
            REQUIRE(palette.getScrollOffset() == 0.f);
        }
        const auto last = palette.entryBounds(palette.sectionCount() - 1, 7);
        REQUIRE(palette.viewportBounds().contains(last));
        NodeKind lastKind {};
        REQUIRE(palette.findKindAt(last.getCentre(), lastKind));
        REQUIRE(lastKind == NodeKind::Equalizer);
        REQUIRE(WorkspaceDock::editorAvailableBounds(dock).getX()
                == dock.leftShelf.getRight() + CanvasUtilityDock::gap);
        for (const auto& [id, bounds] : palette.pointerTargets()) {
            NodeKind kind {};
            REQUIRE(palette.findKindAt(bounds.getCentre(), kind));
            REQUIRE(id == "palette:" + NodeDefinitionRegistry::instance().find(kind)->typeId);
            REQUIRE(palette.railBounds().expanded(0.001f).contains(bounds));
        }
    }
}

TEST_CASE("Node canvas viewport transforms round trip and preserve zoom anchors", "[cycle-v2][canvas]") {
    NodeCanvasViewport viewport;
    viewport.setBounds({ 0.f, 0.f, 1200.f, 800.f });
    viewport.setTransform({ 34.f, 38.f }, 0.58f);
    const Point<float> world { 372.f, 218.f };

    REQUIRE(viewport.toWorld(viewport.toScreen(world)).x == Catch::Approx(world.x));
    REQUIRE(viewport.toWorld(viewport.toScreen(world)).y == Catch::Approx(world.y));

    const Point<float> anchor { 640.f, 360.f };
    const Point<float> before = viewport.toWorld(anchor);
    viewport.zoomAround(anchor, 1.4f);
    const Point<float> after = viewport.toWorld(anchor);
    REQUIRE(after.x == Catch::Approx(before.x));
    REQUIRE(after.y == Catch::Approx(before.y));
    REQUIRE(viewport.centreWorld() == viewport.toWorld(Point<float>(600.f, 400.f)));
}

TEST_CASE("Node canvas viewport snapping is deterministic", "[cycle-v2][canvas]") {
    NodeCanvasViewport viewport;
    REQUIRE(viewport.snap({ 24.f, 26.f }, 10.f) == Point<float>(20.f, 30.f));
    REQUIRE(viewport.snap({ 24.f, 26.f }, 0.f) == Point<float>(24.f, 26.f));
}

TEST_CASE("Node canvas scene shares geometry with typed hit testing", "[cycle-v2][canvas]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "wave", { 100.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", { 500.f, 80.f }));
    graph.addEdge({ "wave", "out", "out", "time", PortDomain::TimeSignal, ConnectionKind::Signal });

    NodeCanvasViewport viewport;
    viewport.setTransform({ 20.f, 30.f }, 1.f);
    NodeCanvasScene sceneBuilder;
    const auto& scene = sceneBuilder.build(graph, viewport);
    const auto outputTarget = std::find_if(scene.targets.begin(), scene.targets.end(), [](const auto& target) {
        return target.semanticId == "output:wave.out";
    });
    REQUIRE(outputTarget != scene.targets.end());

    const auto hit = NodeCanvasHitTester().hitTest(scene, outputTarget->bounds.getCentre());
    REQUIRE(hit.has_value());
    REQUIRE(hit->kind == NodeSceneTargetKind::OutputPort);
    REQUIRE(hit->portAddress().nodeId == "wave");
    REQUIRE(hit->portAddress().portId == "out");
}

TEST_CASE("Node canvas scene invalidates only for relevant revisions", "[cycle-v2][canvas]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::Envelope, "env", {}));
    NodeCanvasViewport viewport;
    NodeCanvasScene scene;

    const auto* firstTargets = scene.build(graph, viewport, 4).targets.data();
    const auto* cachedTargets = scene.build(graph, viewport, 4).targets.data();
    REQUIRE(cachedTargets == firstTargets);

    viewport.panBy({ 1.f, 0.f });
    REQUIRE(scene.build(graph, viewport, 4).viewportRevision == viewport.getRevision());
    REQUIRE(scene.build(graph, viewport, 5).presentationRevision == 5);
    const auto& documentChanged = scene.build(graph, viewport, 5, 99);
    REQUIRE(documentChanged.graphRevision == graph.getRevision());
    REQUIRE(documentChanged.documentRevision == 99);
}

TEST_CASE("Graph document rejects failed loads without replacing active state", "[cycle-v2][canvas][document]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    const String before = document.toJson();

    REQUIRE_FALSE(document.loadJson("<not-a-graph/>", true));
    REQUIRE(document.toJson() == before);
    REQUIRE_FALSE(document.canUndo());
}

TEST_CASE("Graph command dispatcher records semantic edits and undo", "[cycle-v2][canvas][document]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    GraphCommandDispatcher commands(document);
    const size_t initialNodeCount = document.graph().getNodes().size();
    const uint64_t initialRevision = document.revision();

    const auto added = commands.addNode(NodeKind::Envelope, { 100.f, 140.f });
    REQUIRE(added.succeeded());
    REQUIRE(document.graph().getNodes().size() == initialNodeCount + 1);
    REQUIRE(document.revision() == initialRevision + 1);
    REQUIRE(document.lastChange().topologyChanged);
    REQUIRE(document.canUndo());

    REQUIRE(document.undo());
    REQUIRE(document.graph().getNodes().size() == initialNodeCount);
    REQUIRE(document.redo());
    REQUIRE(document.graph().getNodes().size() == initialNodeCount + 1);
}

TEST_CASE("Graph command dispatcher coalesces a drag into one undo entry", "[cycle-v2][canvas][document]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Envelope, "env", { 10.f, 20.f }));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);

    commands.beginCompoundEdit();
    REQUIRE(commands.moveNode("env", { 40.f, 50.f }).succeeded());
    REQUIRE(commands.moveNode("env", { 80.f, 90.f }).succeeded());
    commands.commitCompoundEdit();
    REQUIRE(document.graph().findNode("env")->bounds.getPosition() == Point<float>(80.f, 90.f));

    REQUIRE(document.undo());
    REQUIRE(document.graph().findNode("env")->bounds.getPosition() == Point<float>(10.f, 20.f));
    REQUIRE_FALSE(document.undo());
}

TEST_CASE("Canvas and automation command requests share the same dispatcher", "[cycle-v2][canvas][document]") {
    GraphDocument canvasDocument(NodeGraph::createDemoGraph());
    GraphDocument automationDocument(NodeGraph::createDemoGraph());
    GraphCommandDispatcher canvasCommands(canvasDocument);
    GraphCommandDispatcher automationCommands(automationDocument);

    REQUIRE(canvasCommands.setNodeParameter("voice", "pitch", "Pitch", "4").succeeded());
    REQUIRE(automationCommands.setNodeParameter("voice", "pitch", "Pitch", "4").succeeded());
    REQUIRE(canvasDocument.toJson() == automationDocument.toJson());
}

TEST_CASE("Graph presentation schedules work from semantic change impacts", "[cycle-v2][canvas][presentation]") {
    const NodeGraph graph = NodeGraph::createDemoGraph();
    GraphPresentationModel presentation;
    GraphChangeSet topology;
    topology.topologyChanged = true;
    REQUIRE(presentation.refresh(graph, 1, topology));
    const size_t compilationCount = presentation.compilationCount();
    const size_t previewCount = presentation.previewRenderCount();

    GraphChangeSet layout;
    layout.layoutChanged = true;
    REQUIRE(presentation.refresh(graph, 2, layout));
    REQUIRE(presentation.compilationCount() == compilationCount);
    REQUIRE(presentation.previewRenderCount() == previewCount);

    GraphChangeSet preview;
    preview.parameterImpacts = ParameterImpact::Preview;
    REQUIRE(presentation.refresh(graph, 3, preview));
    REQUIRE(presentation.compilationCount() == compilationCount);
    REQUIRE(presentation.previewRenderCount() == previewCount + 1);
}

TEST_CASE("Voice context parameter refresh updates the published audio plan",
        "[cycle-v2][canvas][presentation][audio]") {
    GraphDocument document(NodeGraph::createDemoGraph());
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    GraphChangeSet topology;
    topology.topologyChanged = true;
    REQUIRE(presentation.refresh(document.graph(), document.revision(), topology));
    const size_t compilationCount = presentation.compilationCount();

    REQUIRE(presentation.compileResult().plan.voiceContexts.front().octave == 0);
    REQUIRE(commands.setNodeParameter("voice", "octave", "Octave", "1").succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));

    REQUIRE(presentation.compilationCount() == compilationCount);
    REQUIRE(presentation.compileResult().plan.voiceContexts.front().octave == 1);
}

TEST_CASE("Graph presentation rejects stale revision results", "[cycle-v2][canvas][presentation]") {
    GraphPresentationModel presentation;
    GraphChangeSet topology;
    topology.topologyChanged = true;
    REQUIRE(presentation.refresh(NodeGraph::createDemoGraph(), 7, topology));
    REQUIRE(presentation.snapshot().facts != nullptr);

    GraphPresentationSnapshot stale;
    stale.graphRevision = 6;
    REQUIRE_FALSE(presentation.acceptSnapshot(std::move(stale)));
    REQUIRE(presentation.snapshot().graphRevision == 7);
}

TEST_CASE("Typed model edits refresh configuration without topology compilation",
        "[cycle-v2][canvas][presentation]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Waveshaper, "shape", {}));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    GraphChangeSet topology;
    topology.topologyChanged = true;
    REQUIRE(presentation.refresh(document.graph(), document.revision(), topology));
    const size_t compilationCount = presentation.compilationCount();
    const uint64_t configurationRevision =
            presentation.compileResult().plan.steps.front().configuration.revision;

    const auto current = std::dynamic_pointer_cast<const CurveNodeModelState>(
            document.graph().findNode("shape")->model);
    FlatCurveModel edited;
    REQUIRE(current != nullptr);
    REQUIRE(current->flatCurve() != nullptr);
    REQUIRE(edited.copyFrom(*current->flatCurve()));
    auto vertices = edited.getVertices();
    vertices.front().y += 0.01f;
    REQUIRE(edited.replaceVertices(std::move(vertices)));
    REQUIRE(commands.replaceNodeModel(
            "shape",
            current->revision(),
            CurveNodeModelState::copyOf(edited, current->revision() + 1)).succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    REQUIRE(presentation.compilationCount() == compilationCount);
    REQUIRE(presentation.compileResult().plan.steps.front().configuration.revision
            == configurationRevision + 1);
}

TEST_CASE("Graph presentation preserves configuration revision history across recompiles",
        "[cycle-v2][canvas][presentation]") {
    const File defaultGraph = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("resources")
            .getChildFile("default.cyclegraph");
    NodeGraph graph = GraphSerializer().fromJsonString(defaultGraph.loadFileAsString());
    GraphNodeFactory factory;
    auto waveshaperParameters = factory.createNode(
            NodeKind::Waveshaper, "defaults", {}).parameters;
    auto irParameters = factory.createNode(
            NodeKind::ImpulseResponse, "defaults", {}).parameters;
    const auto retainGlobalScope = [](std::vector<NodeParameter>& parameters) {
        const auto scope = std::find_if(
                parameters.begin(),
                parameters.end(),
                [](const auto& parameter) {
                    return parameter.id == "processingScope";
                });
        REQUIRE(scope != parameters.end());
        scope->value = "global";
    };
    retainGlobalScope(waveshaperParameters);
    retainGlobalScope(irParameters);
    graph.replaceNodeParameters("waveshaper", std::move(waveshaperParameters));
    graph.replaceNodeParameters("ir", std::move(irParameters));
    GraphDocument document(std::move(graph));
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    GraphChangeSet topology;
    topology.topologyChanged = true;
    REQUIRE(presentation.refresh(document.graph(), document.revision(), topology));
    REQUIRE(presentation.compileResult().succeeded());
    const auto initialAudio = presentation.captureAudio(document.graph(), 128).output.block.samples;
    REQUIRE(presentation.captureAudio(document.graph(), 128).output.block.samples == initialAudio);

    const auto revisionFor = [&](const String& nodeId) {
        const auto& steps = presentation.compileResult().plan.steps;
        String stepIds;
        for (const auto& step : steps) {
            stepIds << step.nodeId << " ";
        }
        const auto found = std::find_if(steps.begin(), steps.end(), [&](const auto& step) {
            return step.nodeId == nodeId;
        });
        INFO("configuration revision requested for " << nodeId << "; steps: " << stepIds);
        REQUIRE(found != steps.end());
        return found->configuration.revision;
    };

    const uint64_t initialRevision = revisionFor("waveshaper");
    const uint64_t initialIrRevision = revisionFor("ir");
    const uint64_t initialEnvelopeRevision = revisionFor("env");
    REQUIRE(commands.setNodeParameter("waveshaper", "pre", "Pre", "0.75").succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    REQUIRE(revisionFor("waveshaper") == initialRevision + 1);
    REQUIRE(presentation.captureAudio(document.graph(), 128).output.block.samples != initialAudio);

    REQUIRE(commands.setNodeParameter("ir", "post", "Post", "0.75").succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    REQUIRE(revisionFor("ir") == initialIrRevision + 1);
    const auto irAudio = presentation.captureAudio(document.graph(), 128).output.block.samples;

    REQUIRE(commands.setNodeParameter("env", "level", "Level", "0.75").succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    REQUIRE(revisionFor("env") == initialEnvelopeRevision + 1);
    REQUIRE(presentation.captureAudio(document.graph(), 128).output.block.samples != irAudio);
}

TEST_CASE("Rich node views are selected through the view module registry", "[cycle-v2][canvas][view]") {
    const auto& registry = NodeViewModuleRegistry::instance();
    REQUIRE(registry.moduleFor(NodeKind::Envelope).capabilities().hostedEditor);
    REQUIRE(registry.moduleFor(NodeKind::TrilinearMesh).capabilities().outputSideControl);
    REQUIRE(registry.moduleFor(NodeKind::Add).capabilities().operationLayoutControl);
    REQUIRE_FALSE(registry.moduleFor(NodeKind::GlobalOutput).capabilities().hostedEditor);
    REQUIRE(registry.moduleFor(NodeKind::Envelope).editorFactory() != nullptr);
    REQUIRE(registry.moduleFor(NodeKind::TrilinearMesh).editorFactory() != nullptr);
    REQUIRE(registry.moduleFor(NodeKind::GlobalOutput).editorFactory() == nullptr);

    const auto bounds = registry.moduleFor(NodeKind::ImpulseResponse)
            .expandedEditorBounds({ 0.f, 0.f, 1400.f, 800.f }, 18.f);
    REQUIRE(bounds.getWidth() == Catch::Approx(1296.f));
    REQUIRE(bounds.getHeight() == Catch::Approx(430.f));

    const auto clampedIrBounds = registry.moduleFor(NodeKind::ImpulseResponse)
            .expandedEditorBounds({ 0.f, 0.f, 900.f, 600.f }, 18.f);
    REQUIRE(clampedIrBounds.getWidth() == Catch::Approx(864.f));
    REQUIRE(clampedIrBounds.getHeight() == Catch::Approx(430.f));

    const auto waveshaperBounds = registry.moduleFor(NodeKind::Waveshaper)
            .expandedEditorBounds({ 0.f, 0.f, 1400.f, 800.f }, 18.f);
    REQUIRE(waveshaperBounds.getWidth() == Catch::Approx(766.f));
    REQUIRE(waveshaperBounds.getHeight() == Catch::Approx(464.f));

    const auto meshBounds = registry.moduleFor(NodeKind::TrilinearMesh)
            .expandedEditorBounds({ 0.f, 0.f, 1200.f, 800.f }, 18.f);
    REQUIRE(meshBounds.getWidth() == Catch::Approx(972.f));
    REQUIRE(meshBounds.getHeight() == Catch::Approx(764.f));

    const auto ultrawideMeshBounds = registry.moduleFor(NodeKind::TrilinearMesh)
            .expandedEditorBounds({ 0.f, 0.f, 2560.f, 1080.f }, 18.f);
    REQUIRE(ultrawideMeshBounds.getWidth() / ultrawideMeshBounds.getHeight()
            == Catch::Approx(1.65f));
    REQUIRE(ultrawideMeshBounds.getCentreX() == Catch::Approx(1280.f));

    const auto modulationBounds = registry.moduleFor(NodeKind::ModulationSource)
            .expandedEditorBounds({ 0.f, 0.f, 1200.f, 800.f }, 18.f);
    REQUIRE(modulationBounds.getWidth() == Catch::Approx(260.f));
    REQUIRE(modulationBounds.getHeight() == Catch::Approx(116.f));

    const auto tripleBounds = registry.moduleFor(NodeKind::ModulationTriple)
            .expandedEditorBounds({ 0.f, 0.f, 1200.f, 800.f }, 18.f);
    REQUIRE(tripleBounds.getWidth() == Catch::Approx(370.f));
    REQUIRE(tripleBounds.getHeight() == Catch::Approx(230.f));
}

TEST_CASE("Every effect view exposes both its compact preview and hosted editor",
        "[cycle-v2][canvas][view][effects]") {
    const auto& registry = NodeViewModuleRegistry::instance();
    for (const NodeKind kind : {
            NodeKind::Unison,
            NodeKind::Reverb,
            NodeKind::Delay,
            NodeKind::Equalizer }) {
        const auto& module = registry.moduleFor(kind);
        REQUIRE(module.capabilities().previewable);
        REQUIRE(module.capabilities().hostedEditor);
        REQUIRE(module.editorFactory() != nullptr);
    }

    const auto reverbBounds = registry.moduleFor(NodeKind::Reverb)
            .expandedEditorBounds({ 0.f, 0.f, 1200.f, 800.f }, 18.f);
    REQUIRE(reverbBounds.getWidth() == Catch::Approx(520.f));
    REQUIRE(reverbBounds.getHeight() == Catch::Approx(520.f));

    const auto delayBounds = registry.moduleFor(NodeKind::Delay)
            .expandedEditorBounds({ 0.f, 0.f, 1200.f, 800.f }, 18.f);
    REQUIRE(delayBounds.getWidth() == Catch::Approx(520.f));
    REQUIRE(delayBounds.getHeight() == Catch::Approx(520.f));
}

TEST_CASE("Cable endpoints follow node movement before a drag transaction commits",
        "[cycle-v2][canvas][scene][cables]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::WaveSource, "source", { 40.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "output", { 420.f, 80.f }));
    graph.addEdge({
            "source", "out", "output", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal });

    NodeCanvasViewport viewport;
    NodeCanvasScene scene;
    constexpr uint64_t presentationRevision = 7;
    constexpr uint64_t documentRevision = 11;
    const auto initialDestination = scene.build(
            graph, viewport, presentationRevision, documentRevision)
            .edges.front().destination;

    REQUIRE(graph.setNodeBounds(
            "output",
            graph.findNode("output")->bounds.withPosition({ 560.f, 190.f })));
    const auto& moved = scene.build(
            graph, viewport, presentationRevision, documentRevision);

    REQUIRE(moved.edges.front().destination != initialDestination);
    REQUIRE(moved.edges.front().destination == viewport.toScreen(
            NodeCanvasScene::portWorldCentre(
                    *graph.findNode("output"), graph.findNode("output")->inputs.front())));
}

TEST_CASE("Fan-out cables stay above intermediate node previews",
        "[cycle-v2][canvas][scene][cables]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Envelope, "envelope", { 40.f, 20.f }));
    for (int index = 0; index < 3; ++index) {
        const String id = "mesh" + String(index);
        graph.addNode(factory.createNode(
                NodeKind::TrilinearMesh, id, { 430.f + 340.f * (float) index, 260.f }));
    }
    graph.addEdge({
            "envelope", "env", "mesh0", "scratch",
            PortDomain::ControlSignal, ConnectionKind::ProcessingAttachment });

    NodeCanvasViewport viewport;
    viewport.setTransform({}, 1.f);
    NodeCanvasScene sceneBuilder;
    const Path firstDirect = sceneBuilder.build(graph, viewport).edges.front().cablePath;
    for (int index = 1; index < 3; ++index) {
        const String id = "mesh" + String(index);
        graph.addEdge({
                "envelope", "env", id, "scratch",
                PortDomain::ControlSignal, ConnectionKind::ProcessingAttachment });
    }

    const auto& scene = sceneBuilder.build(graph, viewport);
    REQUIRE(scene.edges.size() == 3);
    REQUIRE(scene.edges.front().cablePath == firstDirect);

    const Rectangle<float> firstMesh = viewport.toScreen(graph.findNode("mesh0")->bounds);
    const Rectangle<float> secondMesh = viewport.toScreen(graph.findNode("mesh1")->bounds);
    const Path& farCable = scene.edges[2].cablePath;
    REQUIRE(farCable.getBounds().getY() < firstMesh.getY());
    for (int index = 1; index < 3; ++index) {
        const Path& path = scene.edges[(size_t) index].cablePath;
        const auto hit = NodeCanvasHitTester().hitTest(
                scene,
                path.getPointAlongPath(path.getLength() * 0.85f));
        REQUIRE(hit.has_value());
        REQUIRE(hit->kind == NodeSceneTargetKind::Edge);
        REQUIRE(hit->edgeIndex == index);
    }
    for (int sample = 1; sample < 100; ++sample) {
        const Point<float> point = farCable.getPointAlongPath(
                farCable.getLength() * (float) sample / 100.f);
        REQUIRE_FALSE(firstMesh.reduced(3.f).contains(point));
        REQUIRE_FALSE(secondMesh.reduced(3.f).contains(point));
    }
}

TEST_CASE("An isolated cable detours only while a node blocks its direct path",
        "[cycle-v2][canvas][scene][cables]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Envelope, "source", { 40.f, 20.f }));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "output", { 1000.f, 260.f }));
    graph.addEdge({
            "source", "env", "output", "scratch",
            PortDomain::ControlSignal, ConnectionKind::ProcessingAttachment });

    NodeCanvasViewport viewport;
    viewport.setTransform({}, 1.f);
    NodeCanvasScene sceneBuilder;
    const Path direct = sceneBuilder.build(graph, viewport).edges.front().cablePath;
    REQUIRE(sceneBuilder.build(graph, viewport).edges.front().cablePath == direct);

    Node blockingNode = factory.createNode(NodeKind::TrilinearMesh, "blocker", {});
    blockingNode.bounds = blockingNode.bounds.withCentre(
            direct.getPointAlongPath(direct.getLength() * 0.5f));
    graph.addNode(blockingNode);
    const auto& blocked = sceneBuilder.build(graph, viewport);
    REQUIRE(blocked.edges.front().cablePath != direct);
    const Rectangle<float> blocker = graph.findNode("blocker")->bounds.reduced(3.f);
    for (int sample = 1; sample < 100; ++sample) {
        const Path& route = blocked.edges.front().cablePath;
        REQUIRE_FALSE(blocker.contains(route.getPointAlongPath(
                route.getLength() * (float) sample / 100.f)));
    }

    REQUIRE(graph.setNodeBounds(
            "blocker", graph.findNode("blocker")->bounds.withY(700.f)));
    REQUIRE(sceneBuilder.build(graph, viewport).edges.front().cablePath == direct);
}

TEST_CASE("A clear long fan-out keeps its curve when another target is below it",
        "[cycle-v2][canvas][scene][cables]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::Envelope, "envelope", { 40.f, 130.f }));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "upper", { 1200.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "lower", { 400.f, 500.f }));
    graph.addEdge({
            "envelope", "env", "upper", "scratch",
            PortDomain::ControlSignal, ConnectionKind::ProcessingAttachment });

    NodeCanvasViewport viewport;
    viewport.setTransform({}, 1.f);
    NodeCanvasScene sceneBuilder;
    const Path clearCurve = sceneBuilder.build(graph, viewport).edges.front().cablePath;
    graph.addEdge({
            "envelope", "env", "lower", "scratch",
            PortDomain::ControlSignal, ConnectionKind::ProcessingAttachment });

    const auto& scene = sceneBuilder.build(graph, viewport);
    REQUIRE(scene.edges.size() == 2);
    REQUIRE(scene.edges.front().cablePath == clearCurve);
}

TEST_CASE("Pan and Spy share evenly spaced cable presentation positions",
        "[cycle-v2][canvas][scene][pan][spy]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", { 0.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::SpectralLayer, "pan", { 220.f, 80.f }));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", { 520.f, 80.f }));
    graph.addEdge({
            "mesh", "out", "pan", "in",
            PortDomain::ControlSignal, ConnectionKind::Signal });
    graph.addEdge({
            "pan", "out", "ifft", "mag",
            PortDomain::ControlSignal, ConnectionKind::Signal });
    const GraphEdgeIndex edgeIndex(graph.getEdges());

    const Node& mesh = *graph.findNode("mesh");
    const Node& ifft = *graph.findNode("ifft");
    const Point<float> source = NodeCanvasScene::portWorldCentre(mesh, mesh.outputs.front());
    const Point<float> destination = NodeCanvasScene::portWorldCentre(ifft, ifft.inputs.front());
    const Path cablePath = NodeCanvasScene::cablePath(
            source,
            destination,
            mesh.outputs.front().side,
            ifft.inputs.front().side,
            1.f);
    const Point<float> cableMidpoint = cablePath.getPointAlongPath(cablePath.getLength() * 0.5f);
    const Rectangle<float> panOnly = NodeCanvasScene::presentationWorldBounds(
            graph,
            *graph.findNode("pan"),
            edgeIndex);
    REQUIRE(panOnly.getCentreX() == Catch::Approx(cableMidpoint.x));
    REQUIRE(panOnly.getCentreY() == Catch::Approx(cableMidpoint.y));

    NodeCanvasViewport viewport;
    viewport.setTransform({}, 1.f);
    NodeCanvasScene sceneBuilder;
    const auto& panOnlyScene = sceneBuilder.build(graph, viewport, 1, 1);
    const std::vector<int> panEdgeIndices { 0, 1 };
    REQUIRE(panOnlyScene.edges.size() == 1);
    REQUIRE(panOnlyScene.edges.front().inlinePan);
    REQUIRE(panOnlyScene.edges.front().edgeIndices == panEdgeIndices);
    REQUIRE(panOnlyScene.edges.front().source == source);
    REQUIRE(panOnlyScene.edges.front().destination == destination);
    REQUIRE(panOnlyScene.edges.front().cablePath == cablePath);
    REQUIRE(panOnlyScene.edges.front().sourceEndpointVisible);
    REQUIRE(panOnlyScene.edges.front().destinationEndpointVisible);
    REQUIRE(std::none_of(
            panOnlyScene.targets.begin(),
            panOnlyScene.targets.end(),
            [](const auto& target) {
                return target.nodeId == "pan" && target.isPort();
            }));
    REQUIRE(NodeCanvasScene::cableExtraEdgeIndex(graph, 1, edgeIndex) == 0);

    graph.addSignalProbe({
            "probe1", "mesh", "out", "pan", "in", "Spy 1", 0.91f, 0 });
    const Point<float> twoThirds = cablePath.getPointAlongPath(cablePath.getLength() * 2.f / 3.f);
    const Rectangle<float> panWithSpy = NodeCanvasScene::presentationWorldBounds(
            graph,
            *graph.findNode("pan"),
            edgeIndex);
    REQUIRE(panWithSpy.getCentreX() == Catch::Approx(twoThirds.x));
    REQUIRE(panWithSpy.getCentreY() == Catch::Approx(twoThirds.y));
    const auto& incomingProbeScene = sceneBuilder.build(graph, viewport, 1, 1);
    const Point<float> oneThird = cablePath.getPointAlongPath(cablePath.getLength() / 3.f);
    const Point<float> incomingProbeMarker = SignalProbeCanvas::markerCentre(
            *graph.findSignalProbe("probe1"),
            graph,
            incomingProbeScene);
    REQUIRE(incomingProbeMarker.x == Catch::Approx(oneThird.x));
    REQUIRE(incomingProbeMarker.y == Catch::Approx(oneThird.y));

    REQUIRE(graph.removeSignalProbe("probe1"));
    graph.addSignalProbe({
            "probe2", "pan", "out", "ifft", "mag", "Spy 1", 0.08f, 0 });
    const Rectangle<float> outgoingSpyPan = NodeCanvasScene::presentationWorldBounds(
            graph,
            *graph.findNode("pan"),
            edgeIndex);
    REQUIRE(outgoingSpyPan.getCentreX() == Catch::Approx(oneThird.x));
    REQUIRE(outgoingSpyPan.getCentreY() == Catch::Approx(oneThird.y));
    const auto& outgoingProbeScene = sceneBuilder.build(graph, viewport, 1, 1);
    const Point<float> outgoingProbeMarker = SignalProbeCanvas::markerCentre(
            *graph.findSignalProbe("probe2"),
            graph,
            outgoingProbeScene);
    REQUIRE(outgoingProbeMarker.x == Catch::Approx(twoThirds.x));
    REQUIRE(outgoingProbeMarker.y == Catch::Approx(twoThirds.y));
}

TEST_CASE("Cable renderer uses one solid grammar with edit-state semantics",
        "[cycle-v2][canvas][cables]") {
    NodeSceneEdge edge;
    edge.source = { 30.f, 50.f };
    edge.destination = { 210.f, 130.f };
    edge.cablePath = NodeCanvasScene::cablePath(
            edge.source,
            edge.destination,
            PortSide::Right,
            PortSide::Left,
            1.f);

    const std::array<NodeCableStyle, 4> styles {
            NodeCableStyle { Colour(0xff42d3cf), false, false, false, false },
            NodeCableStyle { Colour(0xffff5a5f), true, false, false, false },
            NodeCableStyle { Colour(0xff42d3cf), false, true, false, false },
            NodeCableStyle { Colour(0xff42d3cf), false, false, true, false }
    };
    std::array<uint64_t, styles.size()> checksums {};

    for (size_t i = 0; i < styles.size(); ++i) {
        Image image(Image::ARGB, 240, 180, true);
        Graphics graphics(image);
        NodeCableRenderer::paint(graphics, edge, styles[i], 1.f);
        checksums[i] = imageChecksum(image);
        REQUIRE(checksums[i] != imageChecksum(Image(Image::ARGB, 240, 180, true)));
    }

    for (size_t i = 0; i < checksums.size(); ++i) {
        for (size_t j = i + 1; j < checksums.size(); ++j) {
            REQUIRE(checksums[i] != checksums[j]);
        }
    }
}

TEST_CASE("Canvas legend collapses non-signal domains into Control",
        "[cycle-v2][canvas][legend]") {
    REQUIRE(CanvasChromeMetrics::legendFontSize == 11.f);
    REQUIRE(CanvasChromeMetrics::legendLineLength == 14.f);
    REQUIRE(CanvasChromeMetrics::legendLineWidth == 2.f);
    REQUIRE(CanvasUtilityDock::footerHeight == 30.f);
    REQUIRE(CanvasUtilityDock::preferredLegendHeight == 28.f);

    const Colour control = colourForDomain(PortDomain::ControlSignal);
    REQUIRE(colourForDomain(PortDomain::DomainContext) == control);
    REQUIRE(colourForDomain(PortDomain::MeshField) == control);
    REQUIRE(colourForDomain(PortDomain::EnvelopeSignal) == control);
    REQUIRE(colourForDomain(PortDomain::PitchSignal) == control);
    REQUIRE(colourForDomain(PortDomain::VoiceControlSignal) == control);
    REQUIRE(colourForDomain(PortDomain::TimeSignal) != control);
    REQUIRE(colourForDomain(PortDomain::SpectralMagnitudeSignal) != control);
    REQUIRE(colourForDomain(PortDomain::SpectralPhaseSignal) != control);
}

TEST_CASE("Voice context compact presentation aligns pictograms with ports",
        "[cycle-v2][canvas][compact-editor]") {
    Node voice = GraphNodeFactory().createNode(NodeKind::VoiceContext, "voice", {});

    REQUIRE(VoiceContextCompactEditor::summaryLabel(voice)
            == "Octave offset 0 semitones  ·  1 second");

    voice.parameters = {
            { "octave", "Octave", "1" },
            { "voiceLength", "Voice Length", "0.375" },
            { "pitch", "Pitch", "-5" },
            { "portamento", "Portamento", "1" },
            { "oversampling", "Oversampling", "4x" }
    };
    REQUIRE(VoiceContextCompactEditor::summaryLabel(voice)
            == "Octave offset 12 semitones  ·  1 second  ·  Glide");

    const Rectangle<float> scratch = VoiceContextCompactEditor::portIconBounds(
            voice.bounds, 1.f, 3);
    const Rectangle<float> summary = VoiceContextCompactEditor::summaryBounds(
            voice.bounds,
            1.f);
    REQUIRE(voice.bounds.contains(scratch));
    REQUIRE(voice.bounds.contains(summary));
    REQUIRE_FALSE(summary.intersects(scratch));
    for (int index = 0; index < 4; ++index) {
        const Rectangle<float> icon = VoiceContextCompactEditor::portIconBounds(
                voice.bounds, 1.f, index);
        REQUIRE(icon.getCentreY() == Catch::Approx(
                NodeCanvasScene::portWorldCentre(voice, voice.inputs[(size_t) index]).getY()));
        REQUIRE_FALSE(summary.intersects(icon));
    }
}

TEST_CASE("Voice context shows its semitone offset on the compact canvas",
        "[cycle-v2][canvas][compact-editor][regression]") {
    ScopedJuceInitialiser_GUI gui;
    const Node voice = GraphNodeFactory().createNode(
            NodeKind::VoiceContext, "voice", {});
    Image image(Image::ARGB,
            (int) voice.bounds.getWidth(),
            (int) voice.bounds.getHeight(), true);
    Graphics graphics(image);
    VoiceContextCompactEditor::paintNodeSummary(
            graphics, voice.bounds, 1.f, voice);

    const Rectangle<float> summary = VoiceContextCompactEditor::summaryBounds(
            voice.bounds, 1.f);
    const Rectangle<int> octaveArea(
            (int) summary.getX() + 28, (int) summary.getY() + 43, 118, 33);
    int visiblePixels = 0;
    for (int y = octaveArea.getY(); y < octaveArea.getBottom(); ++y) {
        for (int x = octaveArea.getX(); x < octaveArea.getRight(); ++x) {
            visiblePixels += image.getPixelAt(x, y).getAlpha() != 0;
        }
    }
    REQUIRE(visiblePixels > 20);

    Node shiftedVoice = voice;
    for (NodeParameter& parameter : shiftedVoice.parameters) {
        if (parameter.id == "octave") {
            parameter.value = "1";
        }
    }
    Image shifted(Image::ARGB, image.getWidth(), image.getHeight(), true);
    Graphics shiftedGraphics(shifted);
    VoiceContextCompactEditor::paintNodeSummary(
            shiftedGraphics, shiftedVoice.bounds, 1.f, shiftedVoice);
    REQUIRE(imageChecksum(image) != imageChecksum(shifted));
}

TEST_CASE("Shared Unison preview does not depend on attachment edge order",
        "[cycle-v2][canvas][voice-context][unison]") {
    GraphExecutionPlan plan;
    plan.configurationAttachments = {
            { "unison", "unison", "first", "unison", PortDomain::VoiceControlSignal,
                    ConnectionKind::ConfigurationAttachment, AttachmentType::Unison },
            { "unison", "unison", "second", "unison", PortDomain::VoiceControlSignal,
                    ConnectionKind::ConfigurationAttachment, AttachmentType::Unison }
    };
    CompiledVoiceContext first;
    first.nodeId = "first";
    first.pitchEnvelopeUnitValues = { 0.25f, 0.5f };
    CompiledVoiceContext second;
    second.nodeId = "second";
    second.pitchEnvelopeUnitValues = { 0.75f, 1.f };
    plan.voiceContexts = { first, second };
    const UnisonPreviewContext fallback { 60, 1.0, { 0.5f } };

    REQUIRE(NodeCanvasPresentation::unisonPreviewContextFor(
            plan, "unison", fallback).pitchEnvelopeUnitValues
            == fallback.pitchEnvelopeUnitValues);
}

TEST_CASE("Transform editor exposes FFT and IFFT mode semantics through one geometry contract",
        "[cycle-v2][canvas][compact-editor]") {
    GraphNodeFactory factory;
    const Rectangle<float> panel { 0.f, 0.f, 700.f, 400.f };
    const Point<float> left { 245.f, 61.f };
    const Point<float> right { 535.f, 61.f };
    Node fft = factory.createNode(NodeKind::Fft, "fft", {});
    Node ifft = factory.createNode(NodeKind::Ifft, "ifft", {});

    REQUIRE(TransformCompactEditor::modeAt(fft, panel, left) == TransformMode::Cycle);
    REQUIRE(TransformCompactEditor::modeAt(fft, panel, right) == TransformMode::FixedWindow);
    REQUIRE(TransformCompactEditor::parameterValue(TransformMode::FixedWindow) == "fixedWindow");
    REQUIRE(TransformCompactEditor::subtitle(NodeKind::Fft, TransformMode::FixedWindow) == "fixed window");
    REQUIRE(TransformCompactEditor::status(NodeKind::Fft, TransformMode::Cycle)
            == "Time to freq: chunked by cycle");

    REQUIRE(TransformCompactEditor::modeAt(ifft, panel, left) == TransformMode::Cyclic);
    REQUIRE(TransformCompactEditor::modeAt(ifft, panel, right) == TransformMode::AcyclicCarry);
    REQUIRE(TransformCompactEditor::parameterValue(TransformMode::AcyclicCarry) == "acyclicCarry");
    REQUIRE(TransformCompactEditor::subtitle(NodeKind::Ifft, TransformMode::AcyclicCarry)
            == "carry overlap");
    REQUIRE(TransformCompactEditor::status(NodeKind::Ifft, TransformMode::Cyclic)
            == "Freq to time: cyclic overlap");
}

TEST_CASE("Level mesh and envelope side outputs align with the first gain input", "[cycle-v2][canvas][ports]") {
    GraphNodeFactory factory;
    const auto gain = factory.createNode(NodeKind::Gain, "gain", { 500.f, 120.f });
    const auto input = NodeCanvasScene::portWorldCentre(gain, gain.inputs.front());
    for (const auto kind : { NodeKind::Envelope, NodeKind::TrilinearMesh }) {
        const auto node = factory.createNode(kind, "source", { 20.f, 120.f });
        REQUIRE(NodeCanvasScene::portWorldCentre(node, node.outputs.front()).y == Catch::Approx(input.y));
    }
}
