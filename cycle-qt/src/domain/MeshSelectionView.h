#pragma once

#include <optional>

#include <Inter/PointListInteraction.h>
#include <UI/Presentation/SelectionCursorPresentation.h>

#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "PreparedMeshSelection.h"
#include "SelectionGesture.h"

namespace CycleQt {

// Retained pointer, hover and box facts over an admitted prepared mesh. Sources
// own admission, receipts and preparation; numerical policy remains shared.
class MeshSelectionView final {
public:
    using Context = PointInteractionContext;
    enum class Interior { Keep, Clear };

    MeshSelectionView(PreparedMeshSelection& cache, SelectionGesture& selection,
                      const Dimensions& dimensions, juce::Range<float> phaseLimits);

    void setPhaseLimits(juce::Range<float> limits) { phaseLimits = limits; }
    void beginPointer();
    void position(const Context& context);
    void retainInput(const Context& context);
    bool locate(const Context& context, const MorphPosition& interactionMorph);
    void relocate(const MorphPosition& interactionMorph);
    bool hover(const Context& context, const MorphPosition& interactionMorph);
    bool hover(const Context& context, const MorphPosition& interactionMorph, bool alt);
    SelectionGesture::Context selectionContext(const Context& context) const;
    static SelectionGesture::Context selectionContext(const Context& context, const Vertex2& world, bool alt);
    PointListInteraction::SelectorAction action(const Context& context, bool selectWithRight) const;
    PointListInteraction::SelectorAction action(const Context& context, bool selectWithRight,
                                               const SelectionGesture::Context& selectionInput) const;
    SelectionCursorPresentation::Kind cursor(bool handlesVisible, bool curveVisible, bool boxing, int tool) const;
    void refreshBox();
    void resetBox(Interior interior = Interior::Clear);
    void directViewChanged(const Context& context);
    void notifyingViewChanged(const Context& context);
    void leave();
    void clearBinding(Interior interior = Interior::Clear);

    const PointPointerFeedback& pointer() const { return feedback; }
    const std::optional<Context>& context() const { return input; }
    bool isMouseOver() const { return mouseOver; }
    bool isNearCurve() const { return nearCurve; }
    int highlightedEdge() const { return highlightedCorner; }

private:
    void inspectHover(const Context& context, bool alt);

    PreparedMeshSelection& cache;
    SelectionGesture& selection;
    Dimensions dimensions;
    juce::Range<float> phaseLimits;
    std::optional<Context> input;
    PointPointerFeedback feedback;
    int highlightedCorner { -1 };
    bool mouseOver {};
    bool nearCurve {};
};

}
