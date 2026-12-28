#include <array>
#include <utility>

#include <App/AuthoringToolState.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableMeshProcess.h>
#include <Inter/Interactor.h>
#include <Inter/Interactor2D.h>
#include <UI/Panels/ZoomPanel.h>
#include <UI/Presentation/AuthoringToolPresentation.h>
#include <UI/Presentation/EditMenuPresentation.h>
#include <UI/Presentation/FileMenuPresentation.h>
#include <UI/Presentation/MorphPanelPresentation.h>
#include <UI/Presentation/WorkspaceShortcutPresentation.h>

#include "Dialogs.h"
#include "KeyboardInputHandler.h"
#include "CycleMorphDocument.h"

#include "../App/CycleTour.h"
#include "../Audio/AudioSourceRepo.h"
#include "../Audio/SampleUtils.h"
#include "../Inter/EnvelopeInter2D.h"
#include "../Inter/EnvelopeInter3D.h"
#include "../Inter/SpectrumInter2D.h"
#include "../Inter/SpectrumInter3D.h"
#include "../Inter/WaveformInter2D.h"
#include "../Inter/WaveformInter3D.h"
#include "../UI/Dialogs/PresetPage.h"
#include "../UI/Panels/Console.h"
#include "../UI/Panels/GeneralControls.h"
#include "../UI/Panels/MainPanel.h"
#include "../UI/Panels/Morphing/MorphPanel.h"
#include "../UI/Panels/PlaybackPanel.h"
#include "../UI/Panels/SynthMenuBarModel.h"
#include "../UI/VertexPanels/Spectrum3D.h"
#include "../UI/VertexPanels/Waveform2D.h"
#include "../UI/VertexPanels/Waveform3D.h"
#include "FileManager.h"

namespace {

static_assert(KeyboardInputHandler::CommandNewFile == FileMenuPresentation::newCommandId
        && KeyboardInputHandler::CommandOpenFile == FileMenuPresentation::openCommandId
        && KeyboardInputHandler::CommandSaveFile == FileMenuPresentation::saveCommandId
        && KeyboardInputHandler::CommandSaveAsFile == FileMenuPresentation::saveAsCommandId);
static_assert(KeyboardInputHandler::CommandUndo == EditMenuPresentation::commandIds[0]
        && KeyboardInputHandler::CommandRedo == EditMenuPresentation::commandIds[1]
        && KeyboardInputHandler::CommandEraseSelected == EditMenuPresentation::commandIds[2]
        && KeyboardInputHandler::CommandExtrudeSelected == EditMenuPresentation::commandIds[3]);

using TransportAction = TransportMenuPresentation::Action;

constexpr std::array<std::pair<TransportAction, CommandID>, 6> transportCommands {{
    { TransportAction::TogglePlayback, KeyboardInputHandler::CommandTogglePlayback },
    { TransportAction::Start, KeyboardInputHandler::CommandTransportToStart },
    { TransportAction::End, KeyboardInputHandler::CommandTransportToEnd },
    { TransportAction::PreviousPreset, KeyboardInputHandler::CommandPreviousPreset },
    { TransportAction::NextPreset, KeyboardInputHandler::CommandNextPreset },
    { TransportAction::PresetBrowser, KeyboardInputHandler::CommandShowPresetBrowser }
}};

using MorphPolicyAction = MorphPanelPresentation::PolicyAction;

constexpr std::array<std::pair<MorphPolicyAction, CommandID>, 10> morphPolicyCommands {{
    { MorphPolicyAction::PrimaryTime, KeyboardInputHandler::CommandTimeDimension },
    { MorphPolicyAction::PrimaryRed, KeyboardInputHandler::CommandRedDimension },
    { MorphPolicyAction::PrimaryBlue, KeyboardInputHandler::CommandBlueDimension },
    { MorphPolicyAction::LinkTime, KeyboardInputHandler::CommandToggleYellowLink },
    { MorphPolicyAction::LinkRed, KeyboardInputHandler::CommandToggleRedLink },
    { MorphPolicyAction::LinkBlue, KeyboardInputHandler::CommandToggleBlueLink },
    { MorphPolicyAction::RedStart, KeyboardInputHandler::CommandRedToStart },
    { MorphPolicyAction::RedEnd, KeyboardInputHandler::CommandRedToEnd },
    { MorphPolicyAction::BlueStart, KeyboardInputHandler::CommandBlueToStart },
    { MorphPolicyAction::BlueEnd, KeyboardInputHandler::CommandBlueToEnd }
}};

using ToolAction = AuthoringToolPresentation::Action;

constexpr std::array<std::pair<ToolAction, CommandID>, 4> toolCommands {{
    { ToolAction::Selector, KeyboardInputHandler::CommandSelectTool },
    { ToolAction::Pencil, KeyboardInputHandler::CommandPencilTool },
    { ToolAction::Axe, KeyboardInputHandler::CommandAxeTool },
    { ToolAction::Cycle, KeyboardInputHandler::CommandCycleTool }
}};

const AuthoringToolPresentation::Command* toolCommand(CommandID command) {
    for (const auto& entry : toolCommands) {
        if (entry.second == command) {
            return &AuthoringToolPresentation::command(entry.first);
        }
    }
    return nullptr;
}

using WorkspaceAction = WorkspaceShortcutPresentation::Action;

constexpr std::array<std::pair<WorkspaceAction, CommandID>, 5> workspaceCommands {{
    { WorkspaceAction::ToggleSpectrumDomain, KeyboardInputHandler::CommandToggleMagnitudeDraw },
    { WorkspaceAction::ShowEffects, KeyboardInputHandler::CommandShowFilterTab },
    { WorkspaceAction::ShowWaveform, KeyboardInputHandler::CommandShowResynthesisTab },
    { WorkspaceAction::SetAdditiveMode, KeyboardInputHandler::CommandSetAdditiveMode },
    { WorkspaceAction::SetFilterMode, KeyboardInputHandler::CommandSetFilterMode }
}};

const WorkspaceShortcutPresentation::Command* workspaceCommand(CommandID command) {
    for (const auto& entry : workspaceCommands) {
        if (entry.second == command) {
            return &WorkspaceShortcutPresentation::command(entry.first);
        }
    }
    return nullptr;
}

const MorphPanelPresentation::PolicyShortcut* morphPolicyCommand(CommandID command) {
    for (const auto& entry : morphPolicyCommands) {
        if (entry.second == command) {
            return &MorphPanelPresentation::policyShortcut(entry.first);
        }
    }
    return nullptr;
}

std::optional<TransportAction> transportAction(CommandID command) {
    for (const auto& entry : transportCommands) {
        if (entry.second == command) {
            return entry.first;
        }
    }
    return std::nullopt;
}

int transportKey(TransportMenuPresentation::Key key) {
    using Key = TransportMenuPresentation::Key;
    switch (key) {
        case Key::Space:       return ' ';
        case Key::Return:      return KeyPress::returnKey;
        case Key::Home:        return KeyPress::homeKey;
        case Key::End:         return KeyPress::endKey;
        case Key::Rewind:      return KeyPress::rewindKey;
        case Key::FastForward: return KeyPress::fastForwardKey;
        case Key::P:           return 'p';
        case Key::None:        return 0;
    }
    return 0;
}

int editKey(EditMenuPresentation::Key key) {
    switch (key) {
        case EditMenuPresentation::Key::Z:         return 'z';
        case EditMenuPresentation::Key::Delete:    return KeyPress::deleteKey;
        case EditMenuPresentation::Key::Backspace: return KeyPress::backspaceKey;
        case EditMenuPresentation::Key::E:         return 'e';
        case EditMenuPresentation::Key::None:      return 0;
    }
    return 0;
}

}

KeyboardInputHandler::KeyboardInputHandler(SingletonRepo* repo) :
        SingletonAccessor(repo, "KeyboardInputHandler") {
}

void KeyboardInputHandler::init() {
    position = &getObj(PlaybackPanel);
    waveInter3D 	= &getObj(WaveformInter3D);
    main			= &getObj(MainPanel);
    console 		= &getObj(Console);

    currentInteractor 	= waveInter3D;

    commandManager.setFirstCommandTarget(this);
    commandManager.registerAllCommandsForTarget(this);
    commandManager.getKeyMappings()->resetToDefaultMappings();
}

bool KeyboardInputHandler::keyPressed(const KeyPress &key, juce::Component* component) {
    return commandManager.getKeyMappings()->keyPressed(key, component);
}

ApplicationCommandManager& KeyboardInputHandler::getCommandManager() {
    return commandManager;
}

CommandID KeyboardInputHandler::transportCommand(TransportMenuPresentation::Action action) {
    for (const auto& entry : transportCommands) {
        if (entry.first == action) {
            return entry.second;
        }
    }
    jassertfalse;
    return 0;
}

ApplicationCommandTarget* KeyboardInputHandler::getNextCommandTarget() {
    return nullptr;
}

void KeyboardInputHandler::getAllCommands(Array<CommandID>& commands) {
    const CommandID ids[] = {
        CommandNewFile,
        CommandOpenFile,
        CommandSaveFile,
        CommandSaveAsFile,
        CommandUndo,
        CommandRedo,
        CommandEraseSelected,
        CommandExtrudeSelected,
        CommandTogglePlayback,
        CommandTransportToStart,
        CommandTransportToEnd,
        CommandRedToStart,
        CommandRedToEnd,
        CommandBlueToStart,
        CommandBlueToEnd,
        CommandNavigateMorph,
        CommandNextPreset,
        CommandPreviousPreset,
        CommandShowFilterTab,
        CommandShowResynthesisTab,
        CommandTourPrevious,
        CommandTourNext,
        CommandSetAdditiveMode,
        CommandSetFilterMode,
        CommandShowPresetBrowser,
        CommandDeselectAll,
        CommandConnectSelected,
        CommandToggleYellowLink,
        CommandToggleRedLink,
        CommandToggleBlueLink,
        CommandSelectTool,
        CommandPencilTool,
        CommandAxeTool,
        CommandTimeDimension,
        CommandRedDimension,
        CommandBlueDimension,
        CommandToggleMagnitudeDraw,
        CommandToggleWaveOverlay,
        CommandEscape,
        CommandCycleTool,
        CommandDebugDumpPreset,
      #ifdef _DEBUG
        CommandDebugPrintMesh,
      #endif
    };

    commands.addArray(ids, numElementsInArray(ids));
}

void KeyboardInputHandler::getCommandInfo(CommandID commandID, ApplicationCommandInfo& result) {
    if (const auto* facts = morphPolicyCommand(commandID)) {
        result.setInfo(facts->label, facts->description, facts->category, 0);
        for (int index = 0; index < facts->keyCount; ++index) {
            result.addDefaultKeypress(facts->keys[std::size_t(index)], ModifierKeys(facts->modifiers));
        }
        return;
    }
    if (const auto* facts = toolCommand(commandID)) {
        result.setInfo(facts->label, facts->description, facts->category, 0);
        result.addDefaultKeypress(facts->key, ModifierKeys());
        return;
    }
    if (const auto* facts = workspaceCommand(commandID)) {
        result.setInfo(facts->label, facts->description, facts->category, 0);
        for (int index = 0; index < facts->keyCount; ++index) {
            result.addDefaultKeypress(facts->keys[std::size_t(index)], ModifierKeys(facts->modifiers));
        }
        return;
    }
    if (const auto* facts = EditMenuPresentation::commandForId(commandID)) {
        result.setInfo(facts->label, facts->description, facts->category, 0);
        const int modifiers = (facts->command ? ModifierKeys::commandModifier : 0)
                | (facts->shift ? ModifierKeys::shiftModifier : 0);
        for (int index = 0; index < facts->keyCount; ++index) {
            result.addDefaultKeypress(editKey(facts->keys[static_cast<std::size_t>(index)]), ModifierKeys(modifiers));
        }
        switch (facts->action) {
            case EditMenuPresentation::Action::Undo:
                result.setActive(getObj(EditWatcher).getUndoManager().canUndo());
                break;
            case EditMenuPresentation::Action::Redo:
                result.setActive(getObj(EditWatcher).getUndoManager().canRedo());
                break;
            case EditMenuPresentation::Action::EraseSelected:
                result.setActive(currentInteractor != nullptr && !currentInteractor->getSelected().empty());
                break;
            case EditMenuPresentation::Action::ExtrudeSelected:
                result.setActive(currentInteractor != nullptr && currentInteractor->is3DInteractor());
                break;
            case EditMenuPresentation::Action::Settings:
                break;
        }
        return;
    }
    if (const auto* facts = FileMenuPresentation::commandForId(commandID)) {
        result.setInfo(facts->label, facts->description, facts->category, 0);
        const int modifiers = ModifierKeys::commandModifier | (facts->shift ? ModifierKeys::shiftModifier : 0);
        result.addDefaultKeypress(facts->key, ModifierKeys(modifiers));
        if (facts->action == FileMenuPresentation::Action::Save) {
            result.setActive(getObj(EditWatcher).getHaveEdited());
        }
        return;
    }
    if (const auto action = transportAction(commandID)) {
        const auto& facts = TransportMenuPresentation::command(*action);
        result.setInfo(facts.label, facts.description, facts.category, 0);
        for (int index = 0; index < facts.keyCount; ++index) {
            result.addDefaultKeypress(transportKey(facts.keys[static_cast<std::size_t>(index)]), ModifierKeys());
        }
        return;
    }
    switch (commandID) {
        case CommandNavigateMorph: {
            const auto& facts = MorphPanelPresentation::navigationCommand();
            result.setInfo(facts.label, facts.description, facts.category, 0);
            for (const auto& navigation : MorphPanelPresentation::navigationKeys()) {
                result.addDefaultKeypress(navigation.key, ModifierKeys(navigation.modifiers));
            }
            break;
        }
        case CommandTourPrevious:
            result.setInfo("Previous tour item", "Show the previous tour item.", "Tour", 0);
            result.addDefaultKeypress('[', ModifierKeys());
            break;
        case CommandTourNext:
            result.setInfo("Next tour item", "Show the next tour item.", "Tour", 0);
            result.addDefaultKeypress(']', ModifierKeys());
            break;
        case CommandDeselectAll:
            result.setInfo("Deselect all", "Clear the current selection.", "Edit", 0);
            result.addDefaultKeypress('a', ModifierKeys());
            result.setActive(currentInteractor != nullptr);
            break;
        case CommandConnectSelected:
            result.setInfo("Connect selected", "Connect selected vertices.", "Edit", 0);
            result.addDefaultKeypress('c', ModifierKeys());
            result.setActive(currentInteractor != nullptr && currentInteractor->is3DInteractor());
            break;
        case CommandToggleWaveOverlay:
            result.setInfo("Toggle wave overlay", "Show or hide the wave overlay.", "Graphics", 0);
            result.addDefaultKeypress('w', ModifierKeys());
            result.addDefaultKeypress('\\', ModifierKeys());
            break;
        case CommandEscape:
            result.setInfo("Cancel", "Cancel the current interaction.", "Navigation", 0);
            result.addDefaultKeypress(KeyPress::escapeKey, ModifierKeys());
            break;
        case CommandDebugDumpPreset:
            result.setInfo("Debug dump preset", "Log the current preset XML.", "Debug", 0);
            result.addDefaultKeypress('q', ModifierKeys());
            break;
      #ifdef _DEBUG
        case CommandDebugPrintMesh:
            result.setInfo("Debug print mesh", "Log the current mesh.", "Debug", 0);
            result.addDefaultKeypress('v', ModifierKeys());
            break;
      #endif
        default:
            break;
    }
}

bool KeyboardInputHandler::perform(const InvocationInfo& info) {
    return performCommand(info.commandID, info.keyPress, info.originatingComponent);
}

bool KeyboardInputHandler::performCommand(CommandID commandID, const KeyPress& key, Component* component) {
    ignoreUnused(component);

    bool editedSomething 	= false;
    bool updateBlue			= false;

    auto* itr3D 	 = dynamic_cast<Interactor3D*>(currentInteractor);
    auto& morphPanel = getObj(MorphPanel);

    if(currentInteractor) {
        currentInteractor->flag(DidMeshChange) = false;
        currentInteractor->flag(SimpleRepaint) = false;
    }

    info("command: " << String(int(commandID)) << "\n");

    if (const auto* policy = morphPolicyCommand(commandID)) {
        if (policy->position) {
            morphPanel.triggerValue(policy->dimension, *policy->position);
        } else if (policy->togglesLink) {
            getObj(CycleMorphDocument).toggleLinked(policy->dimension, morphPanel.inputOrigin());
            updateBlue = true;
        } else {
            main->setPrimaryDimension(policy->dimension, true);
            morphPanel.updateHighlights();
        }
    } else if (commandID == CommandNewFile) {
        getObj(SynthMenuBarModel).menuItemSelected(SynthMenuBarModel::NewFile, SynthMenuBarModel::FileMenu);
    } else if (commandID == CommandOpenFile) {
        getObj(SynthMenuBarModel).menuItemSelected(SynthMenuBarModel::OpenFile, SynthMenuBarModel::FileMenu);
    } else if (commandID == CommandSaveFile) {
        getObj(SynthMenuBarModel).menuItemSelected(SynthMenuBarModel::SaveFile, SynthMenuBarModel::FileMenu);
    } else if (commandID == CommandSaveAsFile) {
        getObj(SynthMenuBarModel).menuItemSelected(SynthMenuBarModel::SaveAsFile, SynthMenuBarModel::FileMenu);
    } else if (commandID == CommandUndo) {
        getObj(SynthMenuBarModel).menuItemSelected(SynthMenuBarModel::UndoEdit, SynthMenuBarModel::EditMenu);
    } else if (commandID == CommandRedo) {
        getObj(SynthMenuBarModel).menuItemSelected(SynthMenuBarModel::RedoEdit, SynthMenuBarModel::EditMenu);
    } else if (commandID == CommandTogglePlayback) {
        position->togglePlayback();
    } else if (commandID == CommandTransportToEnd) {
        position->setProgress(1.0f);
    } else if (commandID == CommandTransportToStart) {
        position->resetPlayback(true);
    } else if (commandID == CommandNavigateMorph) {
        const int code = key.getKeyCode();

        if (getObj(CycleTour).isLive() && (code == KeyPress::leftKey || code == KeyPress::rightKey)) {
            code == KeyPress::leftKey ?
                    getObj(CycleTour).showPrevious() :
                    getObj(CycleTour).showNext();
        } else {
            const auto navigation = MorphPanelPresentation::navigationCommandKey(key);
            const int dim = navigation.dimension;
            const float newPosition = navigation.position(morphPanel.getValue(dim),
                    getObj(Waveform3D).getZoomPanel()->rect.w);
            morphPanel.triggerValue(dim, newPosition);

            if (dim == getSetting(CurrentMorphAxis)) {
                position->setProgress(newPosition);
            }
        }
    } else if (commandID == CommandNextPreset) {
        getObj(PresetPage).triggerButtonClick(PresetPage::NextButton);
    } else if (commandID == CommandPreviousPreset) {
        getObj(PresetPage).triggerButtonClick(PresetPage::PrevButton);
    } else if (commandID == CommandShowFilterTab) {
        main->triggerTabClick(1);
    } else if (commandID == CommandShowResynthesisTab) {
        main->triggerTabClick(0);
    } else if (commandID == CommandTourPrevious || commandID == CommandTourNext) {
        if (getObj(CycleTour).isLive()) {
            commandID == CommandTourPrevious ? getObj(CycleTour).showPrevious() :
                                               getObj(CycleTour).showNext();
        }
    } else if (commandID == CommandSetAdditiveMode || commandID == CommandSetFilterMode) {
        getObj(Spectrum3D).triggerButton(commandID == CommandSetAdditiveMode ? CycleTour::IdBttnModeAdditive
                                                                              : CycleTour::IdBttnModeFilter);
    } else if (commandID == CommandShowPresetBrowser) {
        getObj(Dialogs).showPresetBrowserModal();
    } else if (commandID == CommandDeselectAll) {
        currentInteractor->deselectAll();
    } else if (commandID == CommandConnectSelected) {
        if (itr3D) {
            editedSomething = itr3D->connectSelected();
        }
    } else if (commandID == CommandEraseSelected) {
        if (currentInteractor == nullptr) {
            return false;
        }

        currentInteractor->eraseSelected();

        editedSomething = true;
    } else if (commandID == CommandExtrudeSelected) {
        if (itr3D) {
            itr3D->extrudeVertices();
            editedSomething = true;
        }
    } else if (commandID == CommandSelectTool || commandID == CommandPencilTool || commandID == CommandAxeTool) {
        AuthoringToolState(*repo).select(commandID == CommandSelectTool ? Tools::Selector :
                                        commandID == CommandPencilTool ? Tools::Pencil : Tools::Axe);
        getObj(GeneralControls).updateHighlights();
    } else if(commandID == CommandDebugDumpPreset)	{
      #ifdef JUCE_DEBUG
        String detailsString = getObj(Document).getPresetString();
        info(detailsString << "\n");
      #endif
    } else if (commandID == CommandToggleMagnitudeDraw) {
        getSetting(MagnitudeDrawMode) ^= 1;

        Spectrum3D* f = &getObj(Spectrum3D);

        f->modeChanged(getSetting(MagnitudeDrawMode) == 1, true);
        f->updateKnobValue();
        f->setIconHighlightImplicit();
    } else if (commandID == CommandToggleWaveOverlay) {
        if (getSetting(WaveLoaded)) {
            bool isWave = !getSetting(DrawWave);
            getObj(SampleUtils).waveOverlayChanged(isWave);
        } else {
            showConsoleMsg("Load a wave file first!");
        }
    } else if (commandID == CommandEscape) {
        if (getObj(CycleTour).isLive()) {
            getObj(CycleTour).exit();
        } else {
            currentInteractor->deselectAll(true);
        }
    }

  #ifdef _DEBUG
    else if (commandID == CommandDebugPrintMesh) {
        currentInteractor->getMesh()->print(true, false);
    }
  #endif

    else if (commandID == CommandCycleTool) {
        AuthoringToolState(*repo).cycle();
    } else {
        return false;
    }

    finishSelectionEdit(editedSomething, updateBlue);

    return true;
}

void KeyboardInputHandler::finishSelectionEdit(bool editedSomething, bool updateBlue) {
    if (editedSomething) {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
    }

    if (updateBlue) {
        updateLinkedVertexHighlights();
    }

    commandManager.commandStatusChanged();
}

void KeyboardInputHandler::updateLinkedVertexHighlights() {
    getObj(MorphPanel).updateHighlights();

    getObj(WaveformInter3D).setMovingVertsFromSelected();
    getObj(WaveformInter2D).setMovingVertsFromSelected();
    getObj(SpectrumInter2D).setMovingVertsFromSelected();
    getObj(SpectrumInter3D).setMovingVertsFromSelected();
    getObj(EnvelopeInter2D).setMovingVertsFromSelected();
    getObj(EnvelopeInter3D).setMovingVertsFromSelected();
}

void KeyboardInputHandler::setFocusedInteractor(Interactor* interactor, bool isMeshInteractor) {
    currentInteractor = interactor;
    this->isMeshInteractor = isMeshInteractor;
    commandManager.commandStatusChanged();
}

Interactor* KeyboardInputHandler::getCurrentInteractor() {
    return currentInteractor;
}
