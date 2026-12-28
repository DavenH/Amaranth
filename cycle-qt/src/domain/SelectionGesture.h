#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include <App/MeshLibrary.h>
#include <Inter/MeshSelectionTransform.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "VertexCoordinateEdits.h"

namespace CycleQt {

// Source-neutral box/handle lifecycle. Sources prepare hits and frames; shared
// geometry/mutation cores own all projection, affine and collision decisions.
class SelectionGesture final : private SessionHistory::Gesture {
    struct Lifetime;

public:
    struct Context {
        juce::Point<float> pointer;
        Vertex2 world;
        MeshSelectionGeometry::Viewport viewport;
        bool command {};
        bool alt {};
    };

    struct Surface {
        int group;
        Dimensions dimensions;
        bool wrapsPhase {};
        std::optional<int> logicalSelectionGroup;

        int selectedGroup() const { return logicalSelectionGroup.value_or(group); }
    };

    struct HandleCapture {
        std::vector<VertexFrame> frames;
        SelectionTransform::Pivots pivots;
        std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget;
        std::function<MeshSelectionTransform::Result(std::vector<VertexFrame>&,
                const SelectionTransform::Frame&, const Context&)> write;
        // Optional live-owner frames. The owner seals before replacing them;
        // movement writes lastValid in place, preserving original alias order.
        std::vector<VertexFrame>* borrowedFrames {};
        // Original frame preparation may precede down's foreign callbacks.
        std::optional<std::array<Vertex2, 4>> cornersStart;
    };

    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::function<std::vector<MeshSelectionGeometry::VertexMatch>(const Context&, juce::Rectangle<int>)> hits;
        std::function<std::optional<HandleCapture>()> handle;
    };

    struct Movement {
        bool valid {};
        bool prepareLocal {};
        bool firstMove {};
        bool loweredDetail {};
        bool selectionChanged {};
        std::vector<MeshSelectionGeometry::VertexMatch> selectionHits;
        bool removing {};
    };

    struct Completion {
        Binding binding;
        bool accepted {};
        bool prepareLocal {};
        bool loweredDetail {};
        bool recorded {};
        bool selectionChanged {};
        // Cumulative candidate preparation, independent of inverse writes.
        bool releaseIntent {};
        bool moved {};
    };

    SelectionGesture(MeshLibrary& library, SessionHistory& history, VertexCoordinateEdits& edits, Surface surface);
    ~SelectionGesture() override;
    SelectionGesture(const SelectionGesture&) = delete;
    SelectionGesture& operator=(const SelectionGesture&) = delete;
    // The host completes/retires captured input first. Binding an idle source
    // resets only this view's box; durable selection and history remain owned.
    bool bindGroup(int group);
    // Source facts may change while idle without reconstructing a retained box.
    bool setSurface(Surface next);
    bool beginMarquee(Binding binding, const Context& context);
    bool beginHandle(Binding binding, const Context& context, int edge);
    Movement update(const Context& context);
    // Quietly validate and stop further movement before release observers may
    // replace borrowed frames. History remains owned until finish/retire.
    bool seal();
    // Applied completion may touch points beyond the initially captured frames,
    // including an accepted empty-frame continuation. False rolls back only
    // this packet; it does not change cumulative movement/completion intent.
    bool adoptApplied(const VertexValueBatch& packet);
    std::optional<Completion> finish(bool inverse, const std::optional<Context>& context = {}, bool refreshBounds = true);
    bool active() const { return gesture.has_value(); }
    bool boxing() const;
    bool transforming() const;
    const Binding* target() const;
    void retire(const MeshLibrary::LayerTarget& target);
    void clearSelection();
    // Keyboard deselection retains held action, marquee anchor and completion effects.
    void deselectAll();
    void resetBox();
    void ensureView(const Context& context);
    void refreshBox(const Context& context);
    void retagView(const MeshSelectionGeometry::Viewport& viewport);
    bool viewExtentChanged(const MeshSelectionGeometry::Viewport& viewport) const;
    MeshSelectionGeometry::SelectionHandle handle(const Context& context);
    bool contains(const Context& context) const;
    SelectionOverlayPresentation::State overlay(
            std::shared_ptr<const PointOverlayPresentation::Points> selectedWorld,
            int highlightedEdge, bool mouseOver) const;
    std::size_t indexVisits() const { return visits; }
    MeshSelectionTransform::Counts operationCounts() const { return work; }

private:
    enum class Kind { Marquee, Handle };
    struct Gesture {
        Kind kind;
        Binding binding;
        Context initial;
        MeshSelectionGeometry::SelectionBox initialBox;
        HandleCapture handle;
        std::unordered_map<Vertex*, VertexCoordinateEdits::Target> checked;
        bool firstMove { true };
        bool prepared {};
        bool selectionChanged {};
        bool loweredDetail {};
        bool completing {};
        int edge { -1 };
    };

    bool current(const Binding& binding) const;
    static std::vector<VertexFrame>& frames(HandleCapture& handle);
    static const std::vector<VertexFrame>& frames(const HandleCapture& handle);
    bool captureFrames(Gesture& captured);
    static bool preflight(const Gesture& captured);
    Movement updateMarquee(const Context& context);
    Movement updateHandle(const Context& context);
    bool changed() const override { return false; }
    void retire() override;

    MeshLibrary& library;
    SessionHistory& history;
    VertexCoordinateEdits& edits;
    Surface surface;
    std::shared_ptr<Lifetime> lifetime;
    std::optional<Gesture> gesture;
    MeshSelectionGeometry::SelectionBox box;
    std::optional<Context> view;
    std::optional<juce::Rectangle<float>> marquee;
    MeshLibrary::LayerTarget boxTarget;
    std::size_t visits {};
    MeshSelectionTransform::Counts work;
};

}
