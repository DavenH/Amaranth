#include <App/AuthoringToolState.h>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Inter/Interactor.h>
#include <UI/IConsole.h>
#include <UI/MiscGraphics.h>
#include <UI/Widgets/CalloutUtils.h>

#include "GeneralControls.h"
#include "VertexPropertiesPanel.h"
#include "PlaybackPanel.h"

#include "../CycleDefs.h"
#include "../Dialogs/PresetPage.h"
#include "../Panels/Console.h"
#include "../Panels/Morphing/MorphPanel.h"
#include "../VertexPanels/Spectrum2D.h"
#include "../VertexPanels/Spectrum3D.h"

#include "../../App/CycleTour.h"
#include "../../App/Dialogs.h"
#include "../../App/FileManager.h"
#include "../../UI/VisualDsp.h"
#include "../../Audio/AudioSourceRepo.h"
#include "../../Audio/SampleUtils.h"
#include "../../Inter/SpectrumInter3D.h"
#include "../CycleGraphicsUtils.h"
#include "../Presentation/GeneralControlsPresentation.h"

namespace {
    const auto& presetButtons = GeneralControlsPresentation::presetButtons();
    const auto& toolButtons = GeneralControlsPresentation::toolButtons();
    const auto& transportButtons = GeneralControlsPresentation::transportButtons();
    const auto& pauseButton = GeneralControlsPresentation::pauseButton();

    String toolName(int tool) {
        switch (tool) {
            case Tools::Selector:   return "selector";
            case Tools::Pencil:     return "pencil";
            case Tools::Axe:        return "axe";
            case Tools::Nudge:      return "nudge";
            default:                break;
        }

        return "unknown";
    }

    String viewStageName(int stage) {
        switch (stage) {
            case ViewStages::PreProcessing:    return "preProcessing";
            case ViewStages::PostEnvelopes:    return "postEnvelopes";
            case ViewStages::PostSpectrum:     return "postSpectrum";
            case ViewStages::PostFX:           return "postFX";
            default:                           break;
        }

        return "unknown";
    }

    var buttonState(const IconButton& button) {
        auto json = PresetJson::object();
        json->setProperty("highlit", button.isHighlit());
        json->setProperty("applicable", button.isApplicable());
        json->setProperty("visible", button.isVisible());
        json->setProperty("enabled", button.isEnabled());
        return PresetJson::toVar(json);
    }
}

GeneralControls::GeneralControls(SingletonRepo* repo) : 
        SingletonAccessor(repo, "GeneralControls")

    ,	linkYellow(	1, 1, this, repo, "Move the ends of lines in unison", "t, 7")

    ,	waveVerts(	0, 5, this, repo, "Show sample with verts overlay", "w")
    ,	verts(		2, 5, this, repo, "Show verts only", "w")

    ,   play(transportButtons[0].cell.x, transportButtons[0].cell.y, pauseButton.cell.x, pauseButton.cell.y,
             this, repo, transportButtons[0].help, transportButtons[0].keys, pauseButton.help, pauseButton.keys)
    ,   rewind(transportButtons[1].cell.x, transportButtons[1].cell.y, this, repo,
               transportButtons[1].help, transportButtons[1].keys)
    ,   ffwd(transportButtons[2].cell.x, transportButtons[2].cell.y, this, repo,
             transportButtons[2].help, transportButtons[2].keys)

    ,   pointer(toolButtons[0].cell.x, toolButtons[0].cell.y, this, repo, toolButtons[0].help, toolButtons[0].keys)
    ,   pencil(toolButtons[1].cell.x, toolButtons[1].cell.y, this, repo, toolButtons[1].help, toolButtons[1].keys)
    ,   axe(toolButtons[2].cell.x, toolButtons[2].cell.y, this, repo, toolButtons[2].help, toolButtons[2].keys)
    ,   nudge(toolButtons[3].cell.x, toolButtons[3].cell.y, this, repo, toolButtons[3].help, toolButtons[3].keys)

    ,   prev(presetButtons[2].cell.x, presetButtons[2].cell.y, this, repo, presetButtons[2].help, presetButtons[2].keys)
    ,   next(presetButtons[3].cell.x, presetButtons[3].cell.y, this, repo, presetButtons[3].help, presetButtons[3].keys)
    ,   save(presetButtons[0].cell.x, presetButtons[0].cell.y, this, repo, presetButtons[0].help, presetButtons[0].keys)

//	,	snap(		3, 1, this, repo, "Snap")
    ,   tableIcon(presetButtons[1].cell.x, presetButtons[1].cell.y, this, repo, presetButtons[1].help, presetButtons[1].keys) {
}

void GeneralControls::init() {
    dialogs		 = &getObj(Dialogs);
    position 	 = &getObj(PlaybackPanel);
    audioManager = &getObj(AudioSourceRepo);
    fileManager	 = &getObj(FileManager);

    Component* waveTemp[] =  { &waveVerts, 	&verts 						};
    Component* transTemp[] = { &play, 		&rewind, 	&ffwd 			};
    Component* prstTemp[] =  { &save, 		&tableIcon, &prev, 	&next	};
    Component* toolTemp[] =  { &pointer, 	&pencil, 	&axe, 	&nudge	};

    CalloutUtils::addRetractableCallout(waveCO,  wavePO,  repo, 0, 5, waveTemp,  numElementsInArray(waveTemp), 	this, true);
    CalloutUtils::addRetractableCallout(transCO, transPO, repo, transportButtons.front().cell.x,
                                      transportButtons.front().cell.y, transTemp, numElementsInArray(transTemp), this, true);
    CalloutUtils::addRetractableCallout(prstCO,  prstPO,  repo, 2, 3, prstTemp,  numElementsInArray(prstTemp), 	this, true);
    const auto toolTrigger = GeneralControlsPresentation::toolTriggerCell();
    CalloutUtils::addRetractableCallout(toolCO, toolPO, repo, toolTrigger.x, toolTrigger.y,
                                      toolTemp, numElementsInArray(toolTemp), this, true);

    topCallouts.push_back(toolCO.get());
    topCallouts.push_back(prstCO.get());
    topCallouts.push_back(transCO.get());
    topCallouts.push_back(waveCO.get());

    waveVerts.setNotApplicableMessage("Load a wave file first to see the sample view");

    updateHighlights();
}

void GeneralControls::buttonClicked(Button* button) {
    if (button == &waveVerts || button == &verts) {
        if (button != &verts && !getSetting(WaveLoaded)) {
            showImportant("Load a wave file first!");
        } else {
            getObj(PlaybackPanel).stopPlayback();
            bool isWave = (button == &waveVerts);

            getObj(SampleUtils).waveOverlayChanged(isWave);
        }
    } else if (button == &prev) {
        getObj(PresetPage).triggerButtonClick(PresetPage::PrevButton);
    } else if (button == &next) {
        getObj(PresetPage).triggerButtonClick(PresetPage::NextButton);
    } else if (button == &save) {
        fileManager->saveCurrentPreset();
    } else if (button == &linkYellow) {
        getObj(MorphPanel).triggerClick(CycleTour::IdBttnLinkY);
    } else if (button == &tableIcon) {
        getObj(Dialogs).showPresetBrowserModal();
    } else if (button == &play) {
        position->togglePlayback();
    }

    else if (button == &rewind)		position->resetPlayback(true);
    else if (button == &ffwd)		position->setProgress(1.0f);
    else if (button == &pointer)	AuthoringToolState(*repo).select(Tools::Selector);
    else if (button == &pencil)		AuthoringToolState(*repo).select(Tools::Pencil);
    else if (button == &axe)		AuthoringToolState(*repo).select(Tools::Axe);
    else if (button == &nudge)		AuthoringToolState(*repo).select(Tools::Nudge);

    updateHighlights();
    repaint();
}

void GeneralControls::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);

    auto& mg = getObj(MiscGraphics);
    g.setColour(Colour(60, 60, 60));

    const auto caption = [&](GeneralControlsPresentation::Cluster cluster, const char* text,
                             std::initializer_list<Component*> buttons, Component* callout) {
        const auto span = GeneralControlsPresentation::captionSpan(cluster);
        mg.drawJustifiedText(g, text, **(buttons.begin() + span[0]), **(buttons.begin() + span[1]), true, callout);
    };
    caption(GeneralControlsPresentation::Cluster::Tool, "TOOL", { &pointer, &pencil, &axe, &nudge }, toolCO.get());
    caption(GeneralControlsPresentation::Cluster::Preset, "PRESET", { &save, &tableIcon, &prev, &next }, prstCO.get());
    caption(GeneralControlsPresentation::Cluster::Transport, "TRANSPORT", { &play, &rewind, &ffwd }, transCO.get());
    caption(GeneralControlsPresentation::Cluster::Surface, "SURF VIEW", { &waveVerts, &verts }, waveCO.get());
}

void GeneralControls::paintOverChildren(Graphics& g) {
    if (tableIcon.getPendingItems() > 0 && !prstCO->isCollapsed()) {
        juce::Point<int> topLeft = prstCO->getBounds().getTopLeft();
        Rectangle<int> rect = tableIcon.getBounds().translated(topLeft.getX(), topLeft.getY() + 24);
        getObj(MiscGraphics).drawJustifiedText(g, String(tableIcon.getPendingItems()), rect, true, nullptr);
    }
}

void GeneralControls::resized() {
    std::vector<GeneralControlsPresentation::Slot> slots;
    for (const auto* callout : topCallouts) {
        slots.push_back({ callout->getExpandedSize(), callout->isAlwaysCollapsed() });
    }
    const auto frame = GeneralControlsPresentation::frame(getWidth(), getHeight(), slots);
    for (std::size_t index = 0; index < topCallouts.size(); ++index) {
        topCallouts[index]->setBounds(frame.callouts[index]);
    }
}

void GeneralControls::setPlayStopped() {
    play.setState(TwoStateButton::First);
}

void GeneralControls::setPlayStarted() {
    play.setState(TwoStateButton::Second);
}

void GeneralControls::sliderValueChanged(Slider* slider) {
}

void GeneralControls::mouseEnter(const MouseEvent& e) {
    getObj(Console).reset();
}

void GeneralControls::setNumCommunityPresets(int num) {
    tableIcon.setPendingItems(num);

    repaint();
}

var GeneralControls::exportAutomationState() const {
    auto json = PresetJson::object();
    auto tools = PresetJson::object();
    auto surfaceView = PresetJson::object();
    auto transport = PresetJson::object();
    auto buttons = PresetJson::object();

    int currentTool = getSettingValue(Tool);
    int currentViewStage = getSettingValue(ViewStage);

    json->setProperty("schema", "GeneralControls.v1");

    tools->setProperty("current", currentTool);
    tools->setProperty("name", toolName(currentTool));
    tools->setProperty("selector", buttonState(pointer));
    tools->setProperty("pencil", buttonState(pencil));
    tools->setProperty("axe", buttonState(axe));
    tools->setProperty("nudge", buttonState(nudge));
    json->setProperty("tools", PresetJson::toVar(tools));

    surfaceView->setProperty("drawWave", bool(getSettingValue(DrawWave)));
    surfaceView->setProperty("waveLoaded", bool(getSettingValue(WaveLoaded)));
    surfaceView->setProperty("waveVerts", buttonState(waveVerts));
    surfaceView->setProperty("verts", buttonState(verts));
    json->setProperty("surfaceView", PresetJson::toVar(surfaceView));

    transport->setProperty("state", play.isFirstState() ? "stopped" : "playing");
    transport->setProperty("play", buttonState(play));
    transport->setProperty("rewind", buttonState(rewind));
    transport->setProperty("ffwd", buttonState(ffwd));
    json->setProperty("transport", PresetJson::toVar(transport));

    buttons->setProperty("save", buttonState(save));
    buttons->setProperty("previousPreset", buttonState(prev));
    buttons->setProperty("nextPreset", buttonState(next));
    buttons->setProperty("presetBrowser", buttonState(tableIcon));
    buttons->setProperty("linkYellow", buttonState(linkYellow));
    buttons->setProperty("pendingCommunityPresets", tableIcon.getPendingItems());
    json->setProperty("buttons", PresetJson::toVar(buttons));

    json->setProperty("viewStage", currentViewStage);
    json->setProperty("viewStageName", viewStageName(currentViewStage));

    return PresetJson::toVar(json);
}

void GeneralControls::updateHighlights() {
    int newTool = getSetting(Tool);
    pointer	.setHighlit(newTool == Tools::Selector);
    pencil	.setHighlit(newTool == Tools::Pencil);
    axe		.setHighlit(newTool == Tools::Axe);
    nudge	.setHighlit(newTool == Tools::Nudge);

    bool showWave = getSetting(DrawWave) == 1;

    waveVerts.setHighlit(showWave);
    verts.setHighlit(! showWave);
    waveVerts.setApplicable(getSetting(WaveLoaded) == 1);
}

juce::Component* GeneralControls::getComponent(int which) {
    switch (which) {
        case CycleTour::TargSelector: 	return &pointer;
        case CycleTour::TargPencil: 	return &pencil;
        case CycleTour::TargAxe:		return &axe;
        case CycleTour::TargNudge:		return &nudge;
        case CycleTour::TargWaveVerts:	return &waveVerts;
        case CycleTour::TargVerts:		return &verts;
        case CycleTour::TargLinkYellow:	return &linkYellow;
        case CycleTour::TargToolPullout:	return toolPO.get();
        case CycleTour::TargPresetPullout:	return prstPO.get();
        case CycleTour::TargTransportPullout:	return transPO.get();
        case CycleTour::TargWavePullout:	return wavePO.get();
        case CycleTour::TargToolCallout:	return toolCO.get();
        case CycleTour::TargPresetCallout:	return prstCO.get();
        case CycleTour::TargTransportCallout:	return transCO.get();
        case CycleTour::TargWaveCallout:	return waveCO.get();
        default:
            break;
    }

    return nullptr;
}
