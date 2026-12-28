#include "JuceHeader.h"
#include <iterator>
#include <algorithm>
#include <vector>
#include <Definitions.h>
#include <App/SingletonRepo.h>
#include <UI/Layout/IDynamicSizeComponent.h>
#include <UI/Widgets/IconButton.h>
#include <UI/Widgets/PulloutComponent.h>
#include <UI/Widgets/RetractableCallout.h>
#include <UI/MiscGraphics.h>

#include "ControlsPanel.h"
#include "../../CycleGraphicsUtils.h"

using std::ostream;

ControlsPanel::ControlsPanel(Button::Listener* parent, SingletonRepo* repo, bool fillBackground) : SingletonAccessor(
        repo, "ControlsPanel")
    , isHorz(false), parent(parent)
    , fillBackground(fillBackground) {
}

ControlsPanel::~ControlsPanel() {
    removeAllChildren();

    for (int i = 0; i < (int) componentsToDelete.size(); ++i) {
        delete componentsToDelete[i];
        componentsToDelete.set(i, nullptr);
    }
}

void ControlsPanel::paint(Graphics& g) {
    if (fillBackground) {
        getObj(CycleGraphicsUtils).fillBlackground(this, g);
    }

    g.setOpacity(0.5f);

    for(auto&& image : images) {
        g.drawImageAt(image.image, image.x, image.y);
    }

    int span = 26;
    Colour base = Colour::greyLevel(0.11f);
    const float pi = MathConstants<float>::pi;

    static const float zero 		= 0.0 * pi;
    static const float quarter 		= 0.5 * pi;
    static const float half			= 1.0 * pi;
    static const float thrQrtr 		= 1.5 * pi;
    static const float full 		= 2.0 * pi;
    static const float oneAndQrtr 	= 2.5 * pi;
    static const float oneAndHalf 	= 3.0 * pi;
    static const float arcRadius 	= 3.f;
    static const float separation 	= 3.f;

    if (isHorz) {
        for (auto band : bands) {
            if (band->isCurrentlyCollapsed() || ! band->isVisibleDlg()) {
                continue;
            }

            const Rectangle<int>& bandRect = band->getBoundsInParentDelegate();
            Rectangle<float> rect(bandRect.getX() - 1, (getHeight() - span) / 2, bandRect.getWidth() - 3, span);

            Path strokePath;
            strokePath.addRoundedRectangle(rect.getX(), rect.getY() + 1, rect.getWidth(), rect.getHeight() - 1, 2.f);
            strokePath.applyTransform(AffineTransform::translation(-0.5f, -0.5f));

            g.setColour(base);
            g.setColour(Colours::black);
            g.strokePath(strokePath, PathStrokeType(1.f));
        }

        for (auto&& dividedBand : dividedBands) {
            if (!dividedBand.first->isVisibleDlg() || !dividedBand.second->isVisibleDlg()) {
                continue;
             }

            const Rectangle<int>& first = dividedBand.first->getBoundsInParentDelegate();
            const Rectangle<int>& second = dividedBand.second->getBoundsInParentDelegate();

            int middleX 			= first.getX() + first.getWidth();
            int middleY 			= getHeight() / 2;
            int halfSpanExCorner 	= span / 2 - arcRadius;
            int leftX 				= first.getX();
            int firstRight 			= middleX - separation / 2 + 1;
            int secondX 			= middleX + separation / 2 + 1;
            int secondRight 		= second.getRight();
            int lowerY 				= middleY + halfSpanExCorner;
            int topY 				= first.getY();

            Path path;
            path.startNewSubPath(leftX, middleY);
            path.addArc(leftX, topY, arcRadius, arcRadius, thrQrtr, full);
            path.addArc(firstRight - arcRadius, topY, arcRadius, arcRadius, zero, quarter);
            path.addArc(firstRight, middleY - 2 * arcRadius, separation, arcRadius, thrQrtr, quarter);
            path.addArc(secondX, topY, arcRadius, arcRadius, thrQrtr, full);
            path.addArc(secondRight - arcRadius, topY, arcRadius, arcRadius, zero, quarter);
            path.addArc(secondRight - arcRadius, lowerY, arcRadius, arcRadius, quarter, half);
            path.addArc(secondX, lowerY, arcRadius, arcRadius, half, thrQrtr);
            path.addArc(firstRight, middleY + arcRadius, separation, arcRadius, oneAndQrtr, thrQrtr);
            path.addArc(firstRight - arcRadius, lowerY, arcRadius, arcRadius, quarter, half);
            path.addArc(leftX, lowerY, arcRadius, arcRadius, half, thrQrtr);
            path.closeSubPath();

            g.setColour(Colours::black);
            path.applyTransform(AffineTransform::translation(-0.5f, -0.5f));
            g.strokePath(path, PathStrokeType(1.f));
        }
    } else {
        for (auto band : bands) {
            if(band->isCurrentlyCollapsed() || ! band->isVisibleDlg())
                continue;

            const Rectangle<int>& bandRect = band->getBoundsInParentDelegate();

            Path strokePath;
            strokePath.addRoundedRectangle((getWidth() - span) / 2, bandRect.getY(), span - 1, bandRect.getHeight() - 3, 2.f);
            strokePath.applyTransform(AffineTransform::translation(0.5f, -0.5f));

            g.setColour(Colours::black);
            g.strokePath(strokePath, PathStrokeType(1.f));
        }

        for (auto && dividedBand : dividedBands) {
            if (!dividedBand.first->isVisibleDlg() || !dividedBand.second->isVisibleDlg()) {
                continue;
            }

            const Rectangle<int>& first = dividedBand.first->getBoundsInParentDelegate();
            const Rectangle<int>& second = dividedBand.second->getBoundsInParentDelegate();

            float middleX 			= getWidth() / 2;
            float middleY 			= first.getY() + first.getHeight() + 1;
            float halfSpanExCorner 	= span / 2 - arcRadius;
            float leftX 			= first.getX() - 1;					// replaces topY
            float topY 				= first.getY();						// replaces leftX
            float firstLower 		= middleY - separation / 2 + 1;		// replaces firstRgiht
            float secondY 			= middleY + separation / 2 + 1;		// replaces secondX
            float secondLower 		= second.getBottom();				// replaces secondRight
            float rightXSubCorner 	= middleX + halfSpanExCorner - 1;
            float rightX 			= second.getRight();

            Path path;

            if(bandCount[dividedBand.first] > 1) {
                path.startNewSubPath(leftX, (topY + firstLower) / 2);
                path.addArc(leftX, firstLower - arcRadius, arcRadius, arcRadius, thrQrtr, half);
                path.addArc(middleX - 2 * arcRadius, firstLower, arcRadius, separation, full, oneAndHalf);
                path.addArc(leftX, secondY, arcRadius, arcRadius, full, thrQrtr);
                path.addArc(leftX, secondLower - arcRadius, arcRadius, arcRadius, thrQrtr, half);
                path.addArc(rightXSubCorner, secondLower - arcRadius, arcRadius, arcRadius, half, quarter);
                path.addArc(rightXSubCorner, secondY, arcRadius, arcRadius, quarter, zero);
                path.addArc(middleX + arcRadius, firstLower, arcRadius, separation, half, full);
                path.addArc(rightXSubCorner, firstLower - arcRadius, arcRadius, arcRadius, half, quarter);
                path.lineTo(rightX, (topY + firstLower) / 2);
            } else if (bandCount[dividedBand.second] > 1) {
                path.startNewSubPath(rightX, (secondY + secondLower) / 2);
                path.addArc(rightXSubCorner, secondY, arcRadius, arcRadius, quarter, zero);
                path.addArc(middleX + arcRadius, firstLower, arcRadius, separation, half, full);
                path.addArc(rightXSubCorner, firstLower - arcRadius, arcRadius, arcRadius, half, quarter);
                path.addArc(rightX - arcRadius, topY, arcRadius, arcRadius, oneAndQrtr, full);
                path.addArc(leftX, topY, arcRadius, arcRadius, full, thrQrtr);
                path.addArc(leftX, firstLower - arcRadius, arcRadius, arcRadius, thrQrtr, half);
                path.addArc(middleX - 2 * arcRadius, firstLower, arcRadius, separation, full, oneAndHalf);
                path.addArc(leftX, secondY, arcRadius, arcRadius, full, thrQrtr);
                path.lineTo(leftX, (secondY + secondLower) / 2);
            } else {
                path.startNewSubPath(middleX, topY);
                path.addArc(leftX, topY, arcRadius, arcRadius, full, thrQrtr);
                path.addArc(leftX, firstLower - arcRadius, arcRadius, arcRadius, thrQrtr, half);
                path.addArc(middleX - 2 * arcRadius, firstLower, arcRadius, separation, full, oneAndHalf);
                path.addArc(leftX, secondY, arcRadius, arcRadius, full, thrQrtr);
                path.addArc(leftX, secondLower - arcRadius, arcRadius, arcRadius, thrQrtr, half);
                path.addArc(rightXSubCorner, secondLower - arcRadius, arcRadius, arcRadius, half, quarter);
                path.addArc(rightXSubCorner, secondY, arcRadius, arcRadius, quarter, zero);
                path.addArc(middleX + arcRadius, firstLower, arcRadius, separation, half, full);
                path.addArc(rightXSubCorner, firstLower - arcRadius, arcRadius, arcRadius, half, quarter);
                path.addArc(rightX - arcRadius, topY, arcRadius, arcRadius, oneAndQrtr, full);
                path.closeSubPath();
            }

            g.setColour(Colours::black);
            path.applyTransform(AffineTransform::translation(0.5f, -0.5f));
            g.strokePath(path, PathStrokeType(1.f));
        }
    }
}

void ControlsPanel::addButton(IconButton* button) {
    expandableComponents.add(button);
    addAndMakeVisible(button);
}

void ControlsPanel::addDynamicSizeComponent(IDynamicSizeComponent* component, bool manageMemory) {
    jassert(component != nullptr);

    expandableComponents.add(component);

    if(manageMemory) {
        componentsToDelete.add(component);
    }
}

void ControlsPanel::addRetractableCallout(std::unique_ptr<RetractableCallout>& callout,
                                          std::unique_ptr<PulloutComponent>& pullout,
                                          SingletonRepo* repo,
                                          int posX, int posY,
                                          Component** buttonArray,
                                          int numButtons, bool horz) {
    vector<Component*> buttons;

    std::copy(buttonArray, buttonArray + numButtons,
              inserter(buttons, buttons.begin()));

    pullout = std::make_unique<PulloutComponent>(getObj(MiscGraphics).getIcon(posX, posY), buttons, repo, ! horz);
    callout = std::make_unique<RetractableCallout>(buttons, pullout.get(), horz);

    addAndMakeVisible(callout.get());
    expandableComponents.add(callout.get());
}

void ControlsPanel::resized() {
    std::vector<ControlsStripPresentation::Slot> slots;
    slots.reserve(expandableComponents.size());
    for (auto* component : expandableComponents) {
        const bool visible = component->isVisibleDlg();
        slots.push_back(visible
                ? ControlsStripPresentation::Slot { component->getExpandedSize(), component->getCollapsedSize(),
                                                     component->getMinorSize(), true, component->isAlwaysCollapsed() }
                : ControlsStripPresentation::Slot { 0, 0, 0, false });
    }

    stripFrame = ControlsStripPresentation::frame(getWidth(), getHeight(), slots.data(), slots.size());
    isHorz = stripFrame.horizontal;
    spacers.clear();

    for (int index = 0; index < expandableComponents.size(); ++index) {
        const auto& placement = stripFrame.slots[index];
        if (!placement.visible) {
            continue;
        }

        auto* component = expandableComponents[index];
        const auto bounds = placement.bounds;
        component->setCurrentlyCollapsed(placement.collapsed);
        component->setBoundsDelegate(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight());
    }
}

void ControlsPanel::addBand(IDynamicSizeComponent* end) {
    bands.add(end);
}

void ControlsPanel::addDividedBand(IDynamicSizeComponent* start, IDynamicSizeComponent* end) {
    bandCount[start]++;
    bandCount[end]++;

    dividedBands.add(std::pair(start, end));
}

void ControlsPanel::setComponentVisibility(int index, bool isVisible) {
    if (!isPositiveAndBelow(index, expandableComponents.size())) {
        return;
    }

    IDynamicSizeComponent* dsc = expandableComponents[index];

    dsc->setVisibleDlg(isVisible);
}

void ControlsPanel::orphan() {
    parent = nullptr;
}


/*
 *
 * components to delete screws this up... how to avoid double deletion
ControlsPanel& ControlsPanel::operator =(const ControlsPanel& copy)
{
    this->isHorz 				= copy.isHorz;
    this->fillBackground 		= copy.fillBackground;
    this->miscGraphics 			= copy.miscGraphics;
    this->images 				= copy.images;
    this->expandableComponents 	= copy.expandableComponents;
    this->componentsToDelete	= copy.componentsToDelete;
    this->spacers 				= copy.spacers;
    this->parent 				= copy.parent;
    this->bandOffsets 			= copy.bandOffsets;
    this->bands 				= copy.bands;
    this->dividedBands 			= copy.dividedBands;
    this->bandCount 			= copy.bandCount;

    return *this;
}
*/
