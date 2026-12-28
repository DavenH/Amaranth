#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "FlatPointTypes.h"
#include "MeshSelectionView.h"

class Settings;

namespace CycleQt {

// Owning authored paint and retained flat point view facts. The parent admits
// sources and input; the existing cache and gesture retain storage/frame lifetime.
class FlatPointAuthoredView final {
public:
    using Context = PointInteractionContext;

    using Product = FlatPointProduct;

    struct Publication {
        bool admitted {};
        std::uint64_t token {};
        int tool {};
        std::shared_ptr<const PencilPathPresentation::State> pencilPath;
    };

    FlatPointAuthoredView(Settings& settings, PreparedMeshSelection& cache, SelectionGesture& selection,
                           const Dimensions& dimensions, juce::Range<float> phaseLimits);

    bool adoptGeometry(const Rasterization::SnapshotView& snapshot, bool bindingChanged);
    bool preparePreviewGeometry(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const Rasterization::SnapshotView& snapshot, const Publication& facts);
    bool previewing() const { return previewGeometry.has_value(); }
    static bool supportsAction(PointListInteraction::SelectorAction action);
    void metadata(const Publication& facts);
    void publishSelection(const Publication& facts, bool coordinates);
    const Product& product() const { return current; }

    void beginPointer();
    void position(const Context& context);
    bool locate(const Context& context, const MorphPosition& interactionMorph);
    PointListInteraction::SelectorAction action(const Context& context, bool selectWithRight) const;
    SelectionGesture::Context groupContext(const Context& context) const;
    int highlightedEdge() const { return view.highlightedEdge(); }
    const PointPointerFeedback& pointer() const { return view.pointer(); }
    bool hover(const Context& context, const MorphPosition& interactionMorph, const Publication& facts);
    void leave(const Publication& facts);
    void refreshBox();
    void resetBox();
    void clearBinding();
    void directViewChanged(const Context& context, const Publication& facts);
    void notifyingViewChanged(const Context& context, const Publication& facts);

private:
    bool editingAvailable(bool right) const;
    void publishPreviewSelection(const Publication& facts);

    Settings& settings;
    PreparedMeshSelection& cache;
    SelectionGesture& selection;
    MeshSelectionView view;
    Product current;
    std::optional<PreparedMeshSelection::PreparedGeometry> previewGeometry;
};

}
