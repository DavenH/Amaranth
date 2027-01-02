#include "UI/Editors/MeshEditorLayout.h"

#include "UI/EditorChromeLayout.h"
#include "UI/Editors/MorphControlLayout.h"

namespace CycleV2 {

using namespace juce;

MeshEditorLayout::MeshEditorLayout(Rectangle<float> area, int count) :
        content        (area)
    ,   dimensionCount (count) {}

EmbeddedEditorHeaderLayout MeshEditorLayout::headerLayout(Rectangle<float> panel) {
    auto layout = embeddedEditorHeaderLayout(panel, true);
    const float y = panel.getY() + headerHeight * 0.5f;
    layout.header.setHeight(headerHeight);
    layout.title.setY(y - layout.title.getHeight() * 0.5f);
    layout.close.setY(y - layout.close.getHeight() * 0.5f);
    layout.enabled.setY(y - layout.enabled.getHeight() * 0.5f);
    return layout;
}

Rectangle<float> MeshEditorLayout::contentBounds(Rectangle<float> panel) {
    return panel.withTrimmedTop(headerHeight).reduced(10.f);
}

Rectangle<float> MeshEditorLayout::controls() const {
    const float height = jmin(content.getHeight() - 106.f,
            jmax(jmin(340.f, content.getHeight() * 0.62f), content.getHeight() * 0.517f));
    return content.withHeight(dimensionCount == 0 ? content.getHeight() : std::round(height))
            .removeFromRight(MorphControlLayout::width(content.getWidth(), dimensionCount));
}

Rectangle<float> MeshEditorLayout::surface() const {
    const auto right = controls();
    return dimensionCount == 0 ? Rectangle<float>()
            : content.withHeight(right.getHeight()).withRight(right.getX() - 8.f);
}

Rectangle<float> MeshEditorLayout::curve() const {
    return dimensionCount == 0 ? content.withRight(controls().getX() - 10.f)
            : content.withTop(controls().getBottom() + 12.f);
}

Rectangle<float> MeshEditorLayout::staticEditorBounds(Rectangle<float> fullBounds) {
    const auto body = contentBounds(fullBounds);
    const float chrome = fullBounds.getHeight() - body.getHeight();
    return fullBounds.withHeight(chrome + MeshEditorLayout(body, 3).controls().getHeight()
            + MorphControlLayout::inspectorHeader);
}

}
