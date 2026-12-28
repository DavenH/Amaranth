#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Inter/Interactor.h>
#include <UI/Layout/DynamicSizeContainer.h>
#include <UI/Layout/IDynamicSizeComponent.h>
#include <UI/MiscGraphics.h>
#include <UI/MouseOverMessager.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Panel3D.h>
#include <UI/Widgets/CalloutUtils.h>

#include "PanelControls.h"
#include "LayerSelectionClient.h"
#include "../../VertexPanels/Envelope2D.h"
#include "../../Panels/MainPanel.h"
#include "../../CycleGraphicsUtils.h"
#include "../../../Audio/OscillatorLayerState.h"

PanelControls::PanelControls(
		SingletonRepo* 			repo
	,	Interactor* 			interactor
	,	Button::Listener* 		listener
	,	LayerSelectionClient* 	client
	,	const String& 			layerString) :
			SingletonAccessor(repo, "PanelControls")
		, 	layerClient		(client)
		, 	interactor		(interactor)
		, 	scratchLabel	(getObj(MiscGraphics), "s.ch")
		, 	addRemover		(listener, repo, layerString)
		, 	upDownMover		(listener, repo)
		, 	enableCurrent	(5, 5, listener, repo, "Enable " + layerString)
		,	drawLabel		(false)
		,	haveEnablement	(false)
		,	haveDomains		(false)
		,	meshSelector	(nullptr)
		,	layerSelector	(nullptr)
		, 	spacer1			(1)
		, 	spacer2			(2)
		, 	spacer4			(4)
		, 	spacer6			(6)
		, 	spacer8			(8) {
}

void PanelControls::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);

    auto& mg = getObj(MiscGraphics);
    g.setFont(*mg.getSilkscreen());
    g.setColour(Colour::greyLevel(0.64f));

    if (haveDomains) {
        mg.drawJustifiedText(g, "domain", domainBounds);
    }

    if (drawLabel) {
        mg.drawJustifiedText(g, "layer", layerLblBounds);
    }

    Array<IDynamicSizeComponent*>* arrays[] = { &leftItems, &rightItems };
    for (auto* items : arrays) {
        for (auto* item : *items) {
            if (item->outline && !item->isCurrentlyCollapsed()) {
                const auto outline = PanelControlsPresentation::outline(item->getBoundsInParentDelegate(), item->translateUp1);
                Path strokePath;
                strokePath.addRoundedRectangle(outline.bounds, outline.cornerRadius);
                g.setColour(outline.ink);
                g.strokePath(strokePath, PathStrokeType(outline.thickness));
            }
        }
    }

    if (!icon.isNull()) {
        g.drawImageAt(icon, iconBounds.getX(), iconBounds.getY());
    }
}

void PanelControls::resized() {
    applyFrame(presentationFrame());
}

PanelControlsPresentation::Frame PanelControls::presentationFrame() const {
    PanelControlsPresentation::Spec spec;
    for (auto* item : leftItems) {
        spec.leftItems.push_back({ item->getExpandedSize(), item->getDynWidth() });
    }
    for (auto* item : rightItems) {
        spec.rightItems.push_back({ item->getExpandedSize(), item->getDynWidth() });
    }
    spec.sliderCount = sliders.size();
    spec.haveDomains = haveDomains;
    spec.drawLabel = drawLabel;
    spec.haveMeshSelector = meshSelector != nullptr;
    return PanelControlsPresentation::frame(getWidth(), getHeight(), spec);
}

void PanelControls::applyFrame(const PanelControlsPresentation::Frame& frame) {
    if (haveDomains) {
        domainBounds = frame.domainLabel;
        domainCO->setBounds(frame.domainCallout);
    }
    if (drawLabel) {
        layerLblBounds = frame.layerLabel;
    }

    for (int index = 0; index < leftItems.size(); ++index) {
        const auto& bounds = frame.leftItems[index];
        leftItems[index]->setBoundsDelegate(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight());
    }
    for (int index = 0; index < rightItems.size(); ++index) {
        const auto& bounds = frame.rightItems[index];
        rightItems[index]->setBoundsDelegate(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight());
    }
    for (int index = 0; index < sliders.size(); ++index) {
        sliders[index]->setBounds(frame.sliders[index]);
    }
    if (meshSelector != nullptr) {
        meshSelector->setBounds(frame.meshSelector);
    }
}

void PanelControls::addSlider(HSlider* slider) {
    sliders.add(slider);
    addAndMakeVisible(slider);
}

void PanelControls::initialise() {
}

void PanelControls::populateScratchSelector() {
    scratchSelector.clear(dontSendNotification);
    for (const auto& choice : getObj(OscillatorLayerState).scratchChoices()) {
        const int channel = choice.target.channel;
        scratchSelector.addItem(channel == CommonEnums::Null ? String(L"\u2013") : String(channel + 1),
                channel == CommonEnums::Null ? NullScratchChannel : channel + 1);
    }
}

void PanelControls::setScratchSelector(int channel) {
    int id = channel == CommonEnums::Null ? NullScratchChannel : channel + 1;
    scratchSelector.setSelectedId(id, dontSendNotification);
}

void PanelControls::comboBoxChanged(ComboBox* box) {
    if (box == &scratchSelector) {
        const int selectedId = box->getSelectedId();
        const int channel = selectedId == NullScratchChannel ? CommonEnums::Null : selectedId - 1;
        auto& owner = getObj(OscillatorLayerState);
        const auto source = owner.snapshot(interactor->layerType);
        const auto result = owner.setScratch(source.target, owner.scratchTarget(channel), [this] {
            getObj(EditWatcher).setHaveEditedWithoutUndo(true);
        });
        if (!result) {
            return;
        }
        Panel* panel = interactor->panel;
        panel->setSpeedApplicable(result.speedApplicable);
        if (Interactor* opposite = interactor->getOppositeInteractor()) {
            opposite->panel->setSpeedApplicable(result.speedApplicable);
        }
        interactor->triggerRefreshUpdate();
        triggerAsyncUpdate();
    }
}

void PanelControls::handleAsyncUpdate() {
    getObj(MainPanel).grabKeyboardFocus();
}

void PanelControls::addEnablementIcon() {
    enableContainer = std::make_unique<DynamicSizeContainer>(&enableCurrent, 27, 25);
    enableContainer->outline = true;
	enableContainer->translateUp1 = true;

	leftItems.add(&spacer1);
	leftItems.add(enableContainer.get());
	leftItems.add(&spacer6);
	addAndMakeVisible(&enableCurrent);

	haveEnablement = true;
}

void PanelControls::addMeshSelector(Component* selector) {
    this->meshSelector = selector;
    addAndMakeVisible(selector);
}

void PanelControls::addScratchSelector() {
    scratchSelector.setColour(ComboBox::outlineColourId, Colours::black);
	scratchSelector.getProperties().set("indexedCombo", true);
	scratchSelector.addListener(this);
	scratchSelector.setWantsKeyboardFocus(false);

	scratchContainer = std::make_unique<DynamicSizeContainer>(&scratchSelector, 26, 26);
	scratchListener = std::make_unique<MouseOverMessager>(repo, "Set scratch channel", &scratchSelector);

	scratchContainer->width = 26;
	leftItems.add(scratchContainer.get());
	leftItems.add(&spacer2);
	leftItems.add(&scratchLabel);

	addAndMakeVisible(&scratchSelector);
	addAndMakeVisible(&scratchLabel);

	scratchSelector.addListener(this);
}

void PanelControls::addLayerItems(LayerSelectionClient* client, bool includeMover, bool separate) {
    layerSelector = std::make_unique<LayerSelectorPanel>(repo, client);
    layerSelector->outline = true;

	addAndMakeVisible(&addRemover);
	addRightItem(&addRemover, true);
	rightItems.add(&spacer8);

	if(includeMover) {
        addAndMakeVisible(&upDownMover);
        addRightItem(&upDownMover, true);
		rightItems.add(&spacer6);
	}

	Array<IDynamicSizeComponent*>& arr = separate ? leftItems : rightItems;
	arr.add(layerSelector.get());
	arr.add(&spacer2);

	addAndMakeVisible(layerSelector.get());
}

void PanelControls::addLeftItem(IDynamicSizeComponent* item, bool outline) {
    item->outline = outline;
    leftItems.add(item);
}

void PanelControls::addRightItem(IDynamicSizeComponent* item, bool outline) {
    item->outline = outline;
    rightItems.add(item);
}

void PanelControls::addDomainItems(RetractableCallout* domainCO) {
    haveDomains = true;
    this->domainCO = domainCO;
}

void PanelControls::resetSelector() const {
    if (layerSelector != nullptr) {
	    layerSelector->reset();
    }
}

void PanelControls::refreshSelector(bool update) const {
    if (layerSelector != nullptr) {
	    layerSelector->refresh(update);
    }
}

MeshLibrary::LayerMoveResult PanelControls::moveLayer(bool up) const {
    return layerSelector != nullptr ? layerSelector->moveCurrentLayer(up) : MeshLibrary::LayerMoveResult {};
}
