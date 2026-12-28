#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "EnvelopeSelectionTypes.h"
#include "MeshPointMembership.h"

class SingletonRepo;

namespace CycleQt {

class SessionHistory;

// Prepared Envelope authoring over shared gestures and owning topology inverses.
// Toolkit input/painting receives owning products and captured-source receipts.
class EnvelopePointSelection final {
public:
    using Context = PointInteractionContext;
    using Marker = EnvelopeMarkerEditing::Marker;

    using Product = EnvelopeSelectionProduct;
    using Change = EnvelopeSelectionChange;
    using Counts = EnvelopeSelectionCounts;

    EnvelopePointSelection(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> completed,
                           std::function<bool(const MeshLibrary::LayerTarget&)> persistentAccepted = {},
                           MeshPointMembership::Before beforeMutation = {},
                           MeshPointMembership::BeforeDetaching beforeDetaching = {});
    ~EnvelopePointSelection();
    EnvelopePointSelection(const EnvelopePointSelection&) = delete;
    EnvelopePointSelection& operator=(const EnvelopePointSelection&) = delete;

    std::optional<Product> prepareDecoration(const EnvelopeGraphicSource::Publication& publication);
    void discardDecoration();
    void refreshPrepared(const EnvelopeGraphicSource::Publication& publication,
                         const std::function<bool()>& current = {});
    void refreshFacts(bool geometryCurrent = true);
    bool presentationVisible() const;
    void awaitPrepared();
    void retire();
    bool prepareReplay();
    bool editing() const;
    bool ownsInput(std::uint64_t token) const;
    Product product() const;
    Counts operationCounts() const;
    PointPointerFeedback pointerFeedback() const;
    juce::String pointerCoordinates(const PointPointerFeedback& pointer) const;
    bool hover(const Context& context);
    void leave();
    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& accepted = {});
    bool drag(const Context& context, std::uint64_t token);
    bool release(const Context& context, std::uint64_t token);
    bool finishInput();
    bool eraseSelected();
    bool beginExternalTopology(const MeshPointMembership::Binding& binding);
    void externalTopologyStored(const MeshPointMembership::Binding& binding);
    void retireExternalCubes(const MeshPointMembership::Binding& binding, const std::vector<VertCube*>& cubes) const;
    bool cancelPress(std::uint64_t token);
    std::optional<MeshLibrary::LayerTarget> captureViewTarget(const Context& context);
    bool isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const;
    bool viewPointer(const Context& context, const MeshLibrary::LayerTarget& target);
    void directViewChanged(const Context& context);
    void notifyingViewChanged(const Context& context);
    bool completeViewRelease();
    void synchronizeImplicitValue();
    bool deselectAll();
    std::uint64_t captureMarker();
    bool toggleMarker(std::uint64_t token, Marker marker);
    void setScalarObserver(VertexScalarContext::Observer observer);
    std::shared_ptr<const VertexScalarContext> scalarContext() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}
