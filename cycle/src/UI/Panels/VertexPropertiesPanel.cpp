#include <algorithm>

#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include <Inter/Interactor.h>
#include <Inter/Interactor3D.h>
#include <Inter/UndoableActions.h>

#include <UI/IConsole.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Panel3D.h>
#include <UI/Widgets/Knob.h>

#include "MainPanel.h"
#include "VertexPropertiesPanel.h"

#include "Console.h"
#include "Morphing/MorphPanel.h"
#include "../VertexPanels/GuideCurvePanel.h"
#include "../Widgets/HSlider.h"

#include "../../App/CycleTour.h"
#include "../../App/Dialogs.h"
#include "../../App/KeyboardInputHandler.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../Inter/WaveformInter3D.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../UI/Effects/WaveshaperUI.h"

using std::set;

namespace Presentation = VertexPropertiesPresentation;

VertexPropertiesPanel::VertexPropertiesPanel(SingletonRepo* repo) : 
		SingletonAccessor(repo, "VertexPropertiesPanel")
	, 	currentInteractor(0)
	,	gainListener	(this)
	,	ampVsPhaseStr	("component curve")
	,	title			(repo, "VERTEX PARAMS")
{
	title.setColorHSV(0.f, 0.25f);
}

VertexPropertiesPanel::~VertexPropertiesPanel() {
	for (auto p : allProperties) {
		delete p->guideCurveChanBox;
		delete p->gain;
		delete p->messager;
		delete p->slider;
	}
}

void VertexPropertiesPanel::init() {
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        const auto& row = Presentation::row(dimension);
        properties.emplace_back(this, row.initialName, row.help, dimension);
    }
    ampVsPhaseProperties = std::make_unique<VertexProperties>(this, String(), String(), Vertex::Time);

    gainProperties.push_back(ampVsPhaseProperties.get());

    for (int i = 1; i < (int) properties.size(); ++i) {
        gainProperties.push_back(&properties[i]);
    }

    allProperties.push_back(ampVsPhaseProperties.get());

    for (auto& prop : properties) {
        allProperties.push_back(&prop);
    }

    goldfish = getObj(MiscGraphics).getVerdana12();
    silkscreen = getObj(MiscGraphics).getSilkscreen();

    addAndMakeVisible(&sliderArea);
    addAndMakeVisible(&boxArea);
    addAndMakeVisible(&gainArea);
}

void VertexPropertiesPanel::paint(Graphics& g) {
    g.fillAll(Presentation::background());
    const auto& font = *getObj(MiscGraphics).getSilkscreen();
    const auto labels = Presentation::labels(presentationLayout, ampVsPhaseStr,
            [&](const String& text) { return Util::getStringWidth(font, text); });
    for (const auto* text : { &labels.title, &labels.component, &labels.guideTop, &labels.guideBottom, &labels.gain }) {
        if (text->shadow) {
            getObj(MiscGraphics).drawShadowedText(g, text->value, text->baseline.x, text->baseline.y, font, text->brightness);
        } else {
            g.setFont(font);
            g.setColour(text->ink);
            g.drawSingleLineText(text->value, text->baseline.x, text->baseline.y);
        }
    }
    g.setColour(Colours::black);
    g.drawRect(presentationLayout.componentOutline);
}

void VertexPropertiesPanel::resized() {
    presentationLayout = Presentation::layout(getWidth(), getHeight());
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        properties[static_cast<std::size_t>(dimension)].slider->setBounds(
                presentationLayout.scalarRects[static_cast<std::size_t>(dimension)]);
        auto* props = dimension == Vertex::Time ? ampVsPhaseProperties.get()
                : &properties[static_cast<std::size_t>(dimension)];
        props->guideCurveChanBox->setBounds(presentationLayout.guideRects[static_cast<std::size_t>(dimension)]);
        props->gain->setBounds(presentationLayout.gainRects[static_cast<std::size_t>(dimension)]);
    }
    sliderArea.toBack();
    sliderArea.setBounds(presentationLayout.sliderArea);
    gainArea.toBack();
    gainArea.setBounds(presentationLayout.gainArea);
    boxArea.toBack();
    boxArea.setBounds(presentationLayout.guideArea);
}

void VertexPropertiesPanel::mouseEnter(const MouseEvent& e) {
    getObj(Console).updateAll({}, "Parameters of selected vertices. Guide curves warp path of parent lines",
                                 MouseUsage(false, false, false, false));
}

void VertexPropertiesPanel::mouseUp(const MouseEvent& e) {
}

void VertexPropertiesPanel::sliderValueChanged(Slider* slider) {
    if (currentInteractor == nullptr) {
        return;
    }

    const auto property = std::find_if(properties.begin(), properties.end(), [slider](const VertexProperties& props) {
        return props.slider == slider;
    });
    if (property == properties.end()) {
        return;
    }

    const auto prepare = currentInteractor->captureScalarPreparation();
    const int dimension = property->id;
    const auto& itrProps = currentInteractor->vertexProps;
    const VertexPropertyEditing::Context context {
        currentInteractor->getSelectedMovingVerts(),
        itrProps.sliderApplicable[dimension] ? currentInteractor->getMesh() : nullptr,
        currentInteractor->getCollisionDetector(),
        currentInteractor->vertexLimits[dimension],
        itrProps.sliderApplicable[dimension]
    };
    const auto result = scalarEditing.setValue(dimension, slider->getValue(), context);
    if (result.status == VertexPropertyEditing::Status::NotApplicable) {
        showConsoleMsg("Dimension not applicable in this context");
        return;
    }
    if (result.status == VertexPropertyEditing::Status::InvalidValue) {
        slider->setValue(result.controlValue, dontSendNotification);
        showConsoleMsg("Could not apply invalid vertex value");
        return;
    }

    auto effects = VertexPropertyEditing::phaseEffects(VertexPropertyEditing::Phase::Value, false, result.status);
    if (result.accepted()) {
        currentInteractor->resizeFinalBoxSelection(true);
        if (result.refreshSelectedCube) {
            set<VertCube*> lines;
            const auto& selected = currentInteractor->getSelected();
            if (!selected.empty()) {
                if (auto* line = currentInteractor->getClosestLine(selected.front())) {
                    lines.insert(line);
                }
            }
            refreshCube(lines);
        }
        effects = VertexPropertyEditing::phaseEffects(
                VertexPropertyEditing::Phase::Value, getSetting(UpdateGfxRealtime) != 0, result.status);
        if (effects.refresh) {
            currentInteractor->triggerRefreshUpdate();
        }
    } else {
        slider->setValue(result.controlValue, dontSendNotification);
        showConsoleMsg("Could not move without overlapping lines");
    }

    if (effects.completeValue && itrProps.isEnvelope) {
        getObj(EnvelopeInter2D).syncEnvPointsImplicit();
    }
    if (effects.prepare && prepare) {
        prepare();
    }
}

void VertexPropertiesPanel::setSelectedAndCaller(Interactor* interactor)
{
	currentInteractor = interactor;

	updateSliderProperties();
	updateSliderValues(true);
}

void VertexPropertiesPanel::focusGained(Interactor* interactor) {
    setSelectedAndCaller(interactor);
    getObj(KeyboardInputHandler).setFocusedInteractor(interactor, true);
}

void VertexPropertiesPanel::selectionChanged(Mesh*, const vector<VertexFrame>&) {
	updateSliderValues(true);
}

void VertexPropertiesPanel::updateComboBoxes() {
	auto& meshLib = getObj(MeshLibrary);

	int numGuideCurveLayers = meshLib.getLayerGroup(LayerGroups::GroupGuideCurve).size();

	vector<ComboBox*> boxes;

	for (int i = 1; i < numSliders; ++i) {
		boxes.push_back(properties[i].guideCurveChanBox);
	}

	boxes.push_back(ampVsPhaseProperties->guideCurveChanBox);

    const auto choices = Presentation::guideChoices(numGuideCurveLayers);
	for (auto box : boxes) {
		box->clear(dontSendNotification);
        for (const auto& choice : choices) {
            box->addItem(choice.label, choice.id);
        }
	}

	refreshValueBoxesFromSelected();
}

void VertexPropertiesPanel::updateSliderValues(bool ignoreChangeMessage) {
    if (currentInteractor == nullptr) {
        return;
    }

    const auto& selected = currentInteractor->getSelected();
    VertexPropertyEditing::Applicability applicable;
    std::copy_n(currentInteractor->vertexProps.sliderApplicable, Vertex::numElements, applicable.begin());
    const auto summary = scalarEditing.summarize(
            selected, applicable, !selected.empty() && currentInteractor->rasterizerWrapsVertices());
    const auto notification = ignoreChangeMessage ? dontSendNotification : sendNotificationAsync;

    if (summary.empty) {
        for (int dimension = 0; dimension < numSliders; ++dimension) {
            auto& props = properties[dimension];
            props.slider->setValue(summary.values[dimension], notification);
            if (props.guideCurveChanBox != nullptr) {
                props.guideCurveChanBox->setSelectedId(NullGuideCurveId, dontSendNotification);
            }
            if (props.gain != nullptr) {
                props.gain->setValue(0.5, notification);
            }
            if (dimension == Vertex::Amp) {
                ampVsPhaseProperties->guideCurveChanBox->setSelectedId(NullGuideCurveId, dontSendNotification);
                ampVsPhaseProperties->gain->setValue(0.5, notification);
            }
        }
        getObj(MorphPanel).setSelectedCube(nullptr, nullptr, CommonEnums::Null, false);
        return;
    }

    refreshValueBoxesFromSelected();
    set<VertCube*> lines;
    if (auto* line = currentInteractor->getClosestLine(summary.firstVertex)) {
        lines.insert(line);
    }
    refreshCube(lines);

    std::optional<VertexGuideEditing::Gains> closestGains;
    if (!lines.empty()) {
        closestGains = VertexGuideEditing::gains(**lines.begin());
    }
    const auto guideSummary = guideEditing.summarize(selected, closestGains, currentInteractor->dims.numHidden() > 0);

    for (auto* props : allProperties) {
        if (props->slider != nullptr) {
            props->slider->setValue(summary.values[props->id], notification);
        }
        if (props->gain != nullptr) {
            props->gain->setValue(guideSummary.gains[props->id], notification);
        }
    }

    const bool guideGain = VertexPropertySpec::curveUsesGuideGain(lines.size(),
            ampVsPhaseProperties->guideCurveChanBox->getSelectedId() == NullGuideCurveId);
    properties[CurveSldr].slider->name = Presentation::curveCaption(guideGain);
}

void VertexPropertiesPanel::refreshCube(set<VertCube*>& lines) {
    const auto feedback = VertexPropertyEditing::selectedCube(currentInteractor->getSelected(), lines);
    int scratchChannel = CommonEnums::Null;
    if (feedback.cube != nullptr) {
        auto* interactor3D = dynamic_cast<Interactor3D*>(currentInteractor);
        if (interactor3D == nullptr) {
            interactor3D = dynamic_cast<Interactor3D*>(currentInteractor->getOppositeInteractor());
        }
        if (interactor3D != nullptr) {
            auto* panel3D = dynamic_cast<Panel3D*>(interactor3D->panel.get());
            scratchChannel = panel3D->getLayerScratchChannel();
        }
    }

    getObj(MorphPanel).setSelectedCube(feedback.vertex, feedback.cube, scratchChannel,
                                     feedback.cube != nullptr && currentInteractor->vertexProps.isEnvelope);
}

void VertexPropertiesPanel::sliderDragEnded(Slider* slider) {
    if (currentInteractor == nullptr) {
        return;
    }
    const auto prepare = currentInteractor->captureScalarPreparation();
    const auto effects = VertexPropertyEditing::phaseEffects(VertexPropertyEditing::Phase::End, false);
    if (effects.restoreDetail) {
        currentInteractor->triggerRestoreUpdate();
    }
    if (effects.prepare && prepare) {
        prepare();
    }
}

void VertexPropertiesPanel::sliderDragStarted(Slider* slider) {
    if (currentInteractor == nullptr) {
        return;
    }
    const auto effects = VertexPropertyEditing::phaseEffects(
            VertexPropertyEditing::Phase::Down, getSetting(UpdateGfxRealtime) != 0);
    if (effects.reduceDetail) {
        currentInteractor->triggerReduceUpdate();
    }
}

void VertexPropertiesPanel::drawJustifiedText(Graphics& g, String text, Component* component, int y) {
	int width 	 = component->getWidth();
	int strWidth = roundToInt(Util::getStringWidth(*silkscreen, text));
	int x 		 = component->getX() + (width - strWidth) / 2;

	g.setColour(Colour(15, 15, 15));
	g.drawSingleLineText(text, x + 1, y + 1);
	g.setColour(Colours::darkgrey);
	g.drawSingleLineText(text, x, y);
}


void VertexPropertiesPanel::drawSidewaysTextAndLines(Graphics& g, String text, Component* top,
		Component* bottom)
{
	/*
	int height 		= (bottom->getBottom() - top->getY());
	int strWidth 	= Util::getStringWidth(*silkscreen, text);
	int y 			= top->getY() + (height - strWidth) / 2;
	int x 			= 4 * getWidth() / 5;

	AffineTransform transform;
	transform = transform.rotated(M_PI_2);
	transform = transform.translated(x, y);

	g.setColour(Colour(15, 15, 15));
	g.drawTextAsPath(text, transform);
	g.setColour(Colour(90, 90, 90));
	g.drawTextAsPath(text, transform.translated(1, -1));

	g.setColour(Colour(60, 60, 60));
	x += 3;

	if(y - 5 > top->getY() + 5)
	{
		g.drawLine(x + 0.5f, top->getY() + 5, x + 0.5f, y - 5);
		g.drawLine(x + 0.5f, y + strWidth + 5, x + 0.5f, bottom->getBottom() - 5);
	}
	*/
}

void VertexPropertiesPanel::buttonClicked(Button* button) {
}

void VertexPropertiesPanel::comboBoxChanged(ComboBox* box) {
	if (!currentInteractor) {
		box->setSelectedId(NullGuideCurveId, dontSendNotification);

		return;
	}

	int dim = -1;
	for (int i = 0; i < numSliders; ++i) {
		if (box == properties[i].guideCurveChanBox)
			dim = i;
	}

	if (dim < 0) {
		if (!currentInteractor->vertexProps.ampVsPhaseApplicable) {
			showConsoleMsg("This dimension is not applicable in this context");
			return;
		}

		dim = Vertex::Time;
		jassert(box == ampVsPhaseProperties->guideCurveChanBox);
	} else {
		if (!currentInteractor->vertexProps.sliderApplicable[dim]) {
			showConsoleMsg("This dimension is not applicable in this context");
			return;
		}
	}

	vector<Vertex*>& selected = currentInteractor->getSelected();

	if (selected.empty()) {
		box->setSelectedId(NullGuideCurveId, dontSendNotification);

		showConsoleMsg("Select a vertex first!");
		return;
	}

    const int guideIndex = Presentation::guideChannel(box->getSelectedId());

	info("set guide dim to " << dim << "\n");

	vector<VertCube*> affectedLines;
	vector<int> previousMappings;

    for (const auto& mapping : VertexGuideEditing::captureMappings(selected, dim)) {
        affectedLines.push_back(mapping.cube);
        previousMappings.push_back(mapping.channel);
    }

	getObj(EditWatcher).addAction(
			new GuideCurveAssignment(
				currentInteractor->getSingletonRepo(),
				currentInteractor->getUpdateSource(),
				currentInteractor->getMesh(),
				affectedLines, previousMappings, guideIndex, dim), true);

	triggerAsyncUpdate();
}

void VertexPropertiesPanel::gainChanged(Slider* slider, int changeType) {
    if (currentInteractor == nullptr) {
        return;
    }
    const auto property = std::find_if(gainProperties.begin(), gainProperties.end(),
            [slider](const auto* props) { return props->gain == slider; });
    if (property == gainProperties.end()) {
        return;
    }
    const auto* props = *property;
    const auto phase = changeType == ValueChanged ? VertexGuideEditing::Phase::Value
            : changeType == DragStarted ? VertexGuideEditing::Phase::Down : VertexGuideEditing::Phase::End;
    const auto owners = changeType == ValueChanged ? VertexGuideEditing::firstOwners(currentInteractor->getSelected())
            : std::vector<VertCube*>();
    const auto result = guideEditing.gainEvent(phase, props->id, slider->getValue(),
            { owners, currentInteractor->vertexProps.guideCurveApplicable[props->id],
              props->guideCurveChanBox->getSelectedId() == NullGuideCurveId });
    if (result.effects.updateRaw) {
        currentInteractor->postUpdateMessage();
    } else if (result.effects.reduceDetail) {
        currentInteractor->triggerReduceUpdate();
    } else if (result.effects.restoreDetail) {
        currentInteractor->triggerRestoreUpdate();
    }
}

juce::Component* VertexPropertiesPanel::getComponent(int which) {
	switch (which) {
		case CycleTour::TargSliderArea: return &sliderArea;
		case CycleTour::TargTimeSlider: return properties[Vertex::Time].slider;
		case CycleTour::TargPhsSlider: 	return properties[Vertex::Phase].slider;
		case CycleTour::TargAmpSlider: 	return properties[Vertex::Amp].slider;
		case CycleTour::TargKeySlider: 	return properties[Vertex::Red].slider;
		case CycleTour::TargMorphSlider: return properties[Vertex::Blue].slider;
		case CycleTour::TargCrvSlider: 	return properties[Vertex::Curve].slider;

		case CycleTour::TargBoxArea: 	return &boxArea;
		case CycleTour::TargPhsBox: 	return properties[Vertex::Phase].guideCurveChanBox;
		case CycleTour::TargAmpBox: 	return properties[Vertex::Amp].guideCurveChanBox;
		case CycleTour::TargKeyBox: 	return properties[Vertex::Red].guideCurveChanBox;
		case CycleTour::TargModBox: 	return properties[Vertex::Blue].guideCurveChanBox;
		case CycleTour::TargCrvBox: 	return properties[Vertex::Curve].guideCurveChanBox;
		case CycleTour::TargAvpBox: 	return ampVsPhaseProperties->guideCurveChanBox;

		case CycleTour::TargGainArea: 	return &gainArea;
		case CycleTour::TargPhsGain: 	return properties[Vertex::Phase].gain;
		case CycleTour::TargAmpGain: 	return properties[Vertex::Amp].gain;
		case CycleTour::TargKeyGain: 	return properties[Vertex::Red].gain;
		case CycleTour::TargModGain: 	return properties[Vertex::Blue].gain;
		case CycleTour::TargCrvGain: 	return properties[Vertex::Curve].gain;
		case CycleTour::TargAvpGain: 	return ampVsPhaseProperties->gain;
		default: break;
	}

	return nullptr;
}

void VertexPropertiesPanel::refreshValueBoxesFromSelected() {
    if (currentInteractor == nullptr || currentInteractor->dims.numHidden() == 0) {
        return;
    }
    const auto facts = VertexPropertySpec::inspectSelection(currentInteractor->getSelected(), true, 0);
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        auto* props = dimension == Vertex::Time ? ampVsPhaseProperties.get()
                : &properties[static_cast<std::size_t>(dimension)];
        const int channel = facts.guideChannels[static_cast<std::size_t>(dimension)];
        props->guideCurveChanBox->setSelectedId(Presentation::guideId(channel), dontSendNotification);
    }
}

VertexPropertiesPanel::VertexProperties::~VertexProperties() {
	gain 		= nullptr;
	slider 		= nullptr;
	messager	= nullptr;
	guideCurveChanBox	= nullptr;
}

VertexPropertiesPanel::VertexProperties::VertexProperties(
        VertexPropertiesPanel* panel,
        const String& name,
        const String& text,
        int id) :
        id                (id)
    ,   slider            (nullptr)
    ,   guideCurveChanBox (nullptr)
    ,   gain              (nullptr)
    ,   messager          (nullptr) {
	StringArray names;

	names.add("Time");
	names.add("Phase");
	names.add("Amp");
	names.add("Key");
	names.add("Mod");
	names.add("Curve");

	if (panel->currentInteractor != nullptr) {
		Interactor::VertexProps& itrProps = panel->currentInteractor->vertexProps;
		names = itrProps.dimensionNames;
	}

	SingletonRepo* repo  = panel->repo;

	if (name.isNotEmpty()) {
		panel->addAndMakeVisible(slider = new HSlider(repo, name, text, true));

		slider->addListener(panel);
		const auto& row = Presentation::row(id);
		slider->setRange(row.minimum, row.maximum);
	}

	if (name != "time") {
		panel->addAndMakeVisible(guideCurveChanBox = new ComboBox());

		guideCurveChanBox->addListener(panel);
		guideCurveChanBox->setWantsKeyboardFocus(false);
		guideCurveChanBox->setMouseClickGrabsKeyboardFocus(false);
		guideCurveChanBox->setTextWhenNothingSelected(" ");
		guideCurveChanBox->setColour(ComboBox::outlineColourId, Colours::black);
        const auto& spec = Presentation::guideControl();
        guideCurveChanBox->getProperties().set("indexedCombo", spec.indexed);
        guideCurveChanBox->getProperties().set("compactIndexedCombo", spec.compact);
        messager = new MouseOverMessager(repo, Presentation::guideHelp(id, names), guideCurveChanBox);

		panel->addAndMakeVisible(gain = new Knob(panel->repo));

        gain->setRange(spec.minimum, spec.maximum);
        gain->setDefaultValue(static_cast<float>(spec.reset));
		gain->addListener(&panel->gainListener);
        gain->setHint(spec.help);
        gain->setColour(spec.colour);
        gain->setStringFunctions(Presentation::gainFormat(), Presentation::gainFormat(true));
        gain->setDrawValueText(spec.drawValueText);
		if (id == Vertex::Red || id == Vertex::Blue) {
//			guideCurveChanBox->setEnabled(false);
//			gain->setEnabled(false);
		}
	}
}

VertexPropertiesPanel::VertexProperties& VertexPropertiesPanel::VertexProperties::operator=(
		const VertexProperties& copy)
{
	slider 			= copy.slider;
	guideCurveChanBox 	= copy.guideCurveChanBox;
	gain 			= copy.gain;
	messager		= copy.messager;

	id				= copy.id;

	return *this;
}

VertexPropertiesPanel::VertexProperties::VertexProperties(const VertexProperties& copy) {
	this->operator=(copy);
}

void VertexPropertiesPanel::updateSliderProperties() {
	Interactor::VertexProps& itrProps = currentInteractor->vertexProps;
	const StringArray& names = itrProps.dimensionNames;

	jassert(names.size() == (int) properties.size());

	int i = 0;
	for(auto& props : properties) {
		if (props.slider != nullptr) {
			props.slider->name = names[i];
			props.slider->repaint();
			props.slider->setEnabled(itrProps.sliderApplicable[i]);
		}

		int id = props.id;
		if (props.messager != nullptr) {
			props.messager->message =
					itrProps.guideCurveApplicable[i]
						? Presentation::guideHelp(id, names)
						: String();
		}

		if (props.guideCurveChanBox != nullptr) {
			if (!itrProps.guideCurveApplicable[i]) {
				props.guideCurveChanBox->setSelectedId(NullGuideCurveId, dontSendNotification);
			}

			props.guideCurveChanBox->setEnabled(itrProps.guideCurveApplicable[i]);

			if(! itrProps.guideCurveApplicable[i]) {
				props.gain->setValue(0.5, dontSendNotification);
			}

			props.gain->setEnabled(itrProps.guideCurveApplicable[i]);
		}
		++i;
	}

	if (!itrProps.ampVsPhaseApplicable) {
		ampVsPhaseProperties->guideCurveChanBox->setSelectedId(NullGuideCurveId, dontSendNotification);
		ampVsPhaseProperties->gain->setValue(0.5, dontSendNotification);
		ampVsPhaseProperties->messager->message = {};
	} else {
		ampVsPhaseProperties->messager->message = "Set guide curve for component curve";
		// names[Vertex::Amp] + " versus " + names[Vertex::Phase];
	}
	ampVsPhaseStr = Presentation::componentCaption(itrProps.ampVsPhaseApplicable);

	ampVsPhaseProperties->guideCurveChanBox->setEnabled(itrProps.ampVsPhaseApplicable);
	ampVsPhaseProperties->gain->setEnabled(itrProps.ampVsPhaseApplicable);
}

void VertexPropertiesPanel::handleAsyncUpdate() {
	getObj(MainPanel).grabKeyboardFocus();
}

void VertexPropertiesPanel::triggerSliderChange(int dim, float value) {
	properties[dim].slider->setValue(value);
}
