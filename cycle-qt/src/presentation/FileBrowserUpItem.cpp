#include <QPainter>

#include <UI/Presentation/FileBrowserPresentation.h>

#include "FileBrowserUpItem.h"
#include "NativePath.h"

namespace CycleQt {

FileBrowserUpItem::FileBrowserUpItem(QQuickItem* parent) : TextButtonItem(parent) {
}

void FileBrowserUpItem::paint(QPainter* painter) {
    TextButtonItem::paint(painter);
    auto arrow = FileBrowserPresentation::goUpArrow();
    arrow.applyTransform(juce::RectanglePlacement(juce::RectanglePlacement::centred).getTransformToFit(
            arrow.getBounds(), FileBrowserPresentation::goUpImageBounds(int(width()), int(height()))));
    const auto ink = FileBrowserPresentation::goUpArrowInk().withMultipliedAlpha(isEnabled() ? 1.f : 0.4f);
    painter->fillPath(nativePath(arrow), QColor::fromRgba(ink.getARGB()));
}

}
