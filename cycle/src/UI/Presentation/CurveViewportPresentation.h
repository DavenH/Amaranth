#pragma once

#include <vector>

#include <UI/Presentation/ViewportPresentation.h>

struct CurveViewportPresentation {
    struct Layers {
        std::vector<ViewportPresentation::Fill> underlayFills;
        std::vector<ViewportPresentation::Line> underlayLines;
        ViewportPresentation::Background foreground;
    };

    using LayerBuilder = Layers (*)(const ViewportGeometry::Bounds&, const ZoomRect&,
                                   const ViewportGeometry::GridSpec&);

    bool bipolar {};
    Color colourA;
    Color colourB;
    juce::String title;
    juce::Point<float> nameCorner;
    int paddingLeft {};
    int paddingRight {};
    int verticalPadding {};
    ViewportGeometry::GridSpec grid;
    ZoomRect initialZoom;
    ViewportGeometry::ZoomAnchors zoomAnchors;
    // Stateless numeric presentation only. Invoked on the control thread, never by a renderer.
    LayerBuilder layers {};
    bool haveHorizontalScrollbar { true };
    bool haveVerticalScrollbar { true };
};

namespace EffectCurvePresentation {

inline Color colour() {
    return { 0.8f, 0.8f, 0.9f };
}

}
