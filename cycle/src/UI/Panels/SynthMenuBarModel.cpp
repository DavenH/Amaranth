#include <App/CycleAudioOptions.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <App/VertexDisplayOptions.h>
#include <App/WaveformViewState.h>
#include <Definitions.h>
#include <Design/Updating/Updater.h>
#include <Inter/Interactor.h>
#include <Inter/Interactor3D.h>
#include <UI/IConsole.h>
#include <UI/Panels/TimeSurfaceStyles.h>
#include <UI/Presentation/AboutPresentation.h>
#include <UI/Presentation/AudioMenuPresentation.h>
#include <UI/Presentation/DetailReductionPresentation.h>
#include <UI/Presentation/EditMenuPresentation.h>
#include <UI/Presentation/FileMenuPresentation.h>
#include <UI/Presentation/ProcessingStagePresentation.h>
#include <UI/Presentation/TransportMenuPresentation.h>
#include <UI/Presentation/VertexDisplayPresentation.h>
#include <UI/MiscGraphics.h>
#include <Util/Util.h>
#include <Util/CommonEnums.h>

#include <utility>

#include "GeneralControls.h"
#include "SynthMenuBarModel.h"

#include <Updating/MorphUpdate.h>

#include "VertexPropertiesPanel.h"

#include "../CycleDefs.h"
#include "../VertexPanels/Waveform2D.h"
#include "../VertexPanels/Waveform3D.h"

#include "../../App/CycleTour.h"
#include "../../App/MainAppWindow.h"
#include "../../App/Dialogs.h"
#include "../../App/Directories.h"
#include "../../App/FileManager.h"
#include "../../App/KeyboardInputHandler.h"
#include "../../Audio/SampleUtils.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

static_assert(SynthMenuBarModel::About == AboutPresentation::menuId);

static_assert(SynthMenuBarModel::NewFile == FileMenuPresentation::menuIds[0]
        && SynthMenuBarModel::OpenFile == FileMenuPresentation::menuIds[1]
        && SynthMenuBarModel::SaveFile == FileMenuPresentation::menuIds[2]
        && SynthMenuBarModel::SaveAsFile == FileMenuPresentation::menuIds[3]
        && SynthMenuBarModel::RevertToSaved == FileMenuPresentation::menuIds[4]
        && SynthMenuBarModel::LoadSample == FileMenuPresentation::menuIds[5]
        && SynthMenuBarModel::LoadMultiSample == FileMenuPresentation::menuIds[6]
        && SynthMenuBarModel::UnloadSample == FileMenuPresentation::menuIds[7]
        && SynthMenuBarModel::ExitProgram == FileMenuPresentation::menuIds[8]);
static_assert(SynthMenuBarModel::SettingsDialog == EditMenuPresentation::settingsMenuId);
static_assert(SynthMenuBarModel::ViewStageA == ProcessingStagePresentation::entries[0].menuId
        && SynthMenuBarModel::ViewStageB == ProcessingStagePresentation::entries[1].menuId
        && SynthMenuBarModel::ViewStageC == ProcessingStagePresentation::entries[2].menuId
        && SynthMenuBarModel::ViewStageD == ProcessingStagePresentation::entries[3].menuId);
static_assert(SynthMenuBarModel::Reduction1x == DetailReductionPresentation::entries[0].menuId
        && SynthMenuBarModel::Reduction3x == DetailReductionPresentation::entries[1].menuId
        && SynthMenuBarModel::Reduction5x == DetailReductionPresentation::entries[2].menuId);
static_assert(SynthMenuBarModel::ModMatrix == static_cast<int>(AudioMenuPresentation::Action::ModulationMatrix)
        && SynthMenuBarModel::Declick == static_cast<int>(AudioMenuPresentation::Action::Declick)
        && SynthMenuBarModel::BendRange2 == static_cast<int>(AudioMenuPresentation::Action::BendRange2)
        && SynthMenuBarModel::BendRange6 == static_cast<int>(AudioMenuPresentation::Action::BendRange6)
        && SynthMenuBarModel::BendRange12 == static_cast<int>(AudioMenuPresentation::Action::BendRange12));

namespace {

PopupMenu makeAudioMenu(SingletonRepo& repo) {
    const auto facts = CycleAudioOptions(repo).facts();
    PopupMenu bend;
    for (const auto action : AudioMenuPresentation::ranges()) {
        const auto& descriptor = AudioMenuPresentation::command(action);
        bend.addItem(static_cast<int>(action), descriptor.label, true,
                     AudioMenuPresentation::checked(action, facts));
    }
    PopupMenu result;
    for (const auto action : AudioMenuPresentation::rows()) {
        if (!action) {
            result.addSeparator();
        } else if (*action == AudioMenuPresentation::Action::PitchBendRange) {
            result.addSubMenu(AudioMenuPresentation::command(*action).label, bend, true, Image(), false);
        } else {
            const auto& descriptor = AudioMenuPresentation::command(*action);
            result.addItem(static_cast<int>(*action), descriptor.label, true,
                           AudioMenuPresentation::checked(*action, facts));
        }
    }
    return result;
}

}


SynthMenuBarModel::SynthMenuBarModel(SingletonRepo* repo) : SingletonAccessor(repo, "SynthMenuBarModel") {
}

/** This method must return a list of the names of the menus. */
StringArray SynthMenuBarModel::getMenuBarNames() {
	StringArray array;

    array.add(FileMenuPresentation::title);
    array.add(EditMenuPresentation::title);
    array.add(TransportMenuPresentation::title);
	array.add("View");
    array.add(AudioMenuPresentation::title);
	array.add(AboutPresentation::menuTitle);

	return array;
}

/** This should return the popup menu to display for a given top-level menu.

 @param topLevelMenuIndex	the index of the top-level menu to show
 @param menuName		 the name of the top-level menu item to show
 */
PopupMenu SynthMenuBarModel::getMenuForIndex(int topLevelMenuIndex, const String& menuName) {
	getSetting(LastPopupClickedHorz) 	= false;
	getSetting(LastPopupClickedTransp)	= false;

	PopupMenu menu;
    auto* commandManager = &getObj(KeyboardInputHandler).getCommandManager();

	if (topLevelMenuIndex == FileMenu) {
        for (const auto action : FileMenuPresentation::rows()) {
            if (!action) {
                menu.addSeparator();
                continue;
            }
          #if PLUGIN_MODE
            if (*action == FileMenuPresentation::Action::Exit) {
                continue;
            }
          #endif
            const auto& command = FileMenuPresentation::command(*action);
            if (command.commandId != 0) {
                menu.addCommandItem(commandManager, command.commandId);
            } else {
                menu.addItem(command.menuId, command.label);
            }
        }
	} else if (topLevelMenuIndex == EditMenu) {
        auto& undoManager = editWatcher->getUndoManager();
        for (const auto action : EditMenuPresentation::rows()) {
            if (!action) {
                menu.addSeparator();
                continue;
            }
            const auto& command = EditMenuPresentation::command(*action);
            if (*action == EditMenuPresentation::Action::Undo || *action == EditMenuPresentation::Action::Redo) {
                const bool undo = *action == EditMenuPresentation::Action::Undo;
                const bool available = undo ? undoManager.canUndo() : undoManager.canRedo();
                const auto description = available
                        ? (undo ? undoManager.getUndoDescription() : undoManager.getRedoDescription()) : String();
                const auto label = EditMenuPresentation::historyLabel(*action, available, description.toStdString());
                menu.addCommandItem(commandManager, command.commandId, String(label));
            } else if (command.commandId != 0) {
                menu.addCommandItem(commandManager, command.commandId);
            } else {
                menu.addItem(command.menuId, command.label);
            }
        }
	} else if (topLevelMenuIndex == TransportMenu) {
        for (const auto action : TransportMenuPresentation::rows()) {
            if (action) {
                menu.addCommandItem(commandManager, KeyboardInputHandler::transportCommand(*action));
            } else {
                menu.addSeparator();
            }
        }
	} else if (topLevelMenuIndex == ViewMenu) {
		menu.addItem(WaveformWaterfall, "Waveform waterfall", 		true, WaveformViewState(*repo).waterfallEnabled());
        menu.addItem(DrawScales, VertexDisplayPresentation::scalesLabel, true, VertexDisplayOptions(*repo).scalesChecked());
        menu.addItem(VertsOnHover, VertexDisplayPresentation::label, true, VertexDisplayOptions(*repo).checked());

		menu.addSeparator();

        {
            const ScalarSurfaceTimeStyle style = ScalarSurfaceMaterial::timeSurfaceStyle();
            auto surfaceMenu = TimeSurfaceStyles::menu(style, TimeSurfaceFirst);
            menu.addSubMenu(TimeSurfaceStyles::title, surfaceMenu, true);
        }

        {
            const WaveformViewState view(*repo);
            const int stage = view.processingStage();
            const int drawWave = view.rawDrawWave();
            PopupMenu waveformMenu;
            for (const auto& entry : ProcessingStagePresentation::entries) {
                waveformMenu.addItem(entry.menuId, entry.label,
                                    ProcessingStagePresentation::enabled(entry.stage, drawWave), stage == entry.stage);
            }
            menu.addSubMenu(ProcessingStagePresentation::title, waveformMenu, true);
        }


		{
			PopupMenu sizeMenu;
            const int scale = VertexDisplayOptions(*repo).rawPointSize();
            for (const auto& entry : VertexDisplayPresentation::pointSizeEntries) {
                sizeMenu.addItem(entry.menuId, entry.label, true, scale == entry.scale);
            }

            menu.addSubMenu(VertexDisplayPresentation::pointSizeTitle, sizeMenu);
		}

        {
            const int factor = WaveformViewState(*repo).detailReductionFactor();
            PopupMenu reductionMenu;
            for (const auto& entry : DetailReductionPresentation::entries) {
                reductionMenu.addItem(entry.menuId, entry.label, true, factor == entry.factor);
            }
            menu.addSubMenu(DetailReductionPresentation::title, reductionMenu);
        }

		PopupMenu sampleMenu;

		sampleMenu.addItem(InterpWaveCycles, 	"Interpolate", true, getSetting(InterpWaveCycles) == 1);
		sampleMenu.addItem(WrapWaveCycles, 		"Wrap cycles", true, getSetting(WrapWaveCycles) == 1);
		menu.addSubMenu("Sample Display", sampleMenu, true);
    } else if (topLevelMenuIndex == AudioMenu) {
        menu = makeAudioMenu(*repo);
	} else if(topLevelMenuIndex == HelpMenu) {
		menu.addSeparator();

		PopupMenu tutMenu;

		int i = 0;
		for(auto& file : tutorials) {
			XmlDocument doc(file);
			std::unique_ptr<XmlElement> elem = doc.getDocumentElement(true);

			String name = elem->getStringAttribute("title", file.getFileNameWithoutExtension());
			tutMenu.addItem(Tutorials + i++, name, true, false);
		}

		menu.addSubMenu("Tutorials", tutMenu, true);

		menu.addItem(Help, 				"Online Help");
		//menu.addItem(Cheatsheet, 		"Cheatsheet");
		menu.addItem(About, AboutPresentation::menuLabel);
	}

	return menu;
}

/** This is called when a menu item has been clicked on.

 @param menuItemID	   the item ID of the PopupMenu item that was selected
 @param topLevelMenuIndex	the index of the top-level menu from which the item was
 chosen (just in case you've used duplicate ID numbers
 on more than one of the popup menus)
 */
void SynthMenuBarModel::menuItemSelected(int item, int topLevelMenuIndex) {
	bool editedSomething = false;

	if (topLevelMenuIndex == FileMenu) {
		if (item == NewFile) {
			dialogs->promptForSaveApplicably(Dialogs::LoadEmptyPreset);
		} else if (item == OpenFile) {
			dialogs->promptForSaveApplicably(Dialogs::ShowOpenPresetDialog);
		} else if (item == SaveFile) fileMgr->saveCurrentPreset();
		else if (item == SaveAsFile) dialogs->showPresetSaveAsDialog();
		else if (item == RevertToSaved) fileMgr->revertCurrentPreset();
		else if (item == LoadSample) {
			dialogs->showOpenWaveDialog(nullptr, String(), DialogActions::TrackPitchAction);
		} else if (item == LoadMultiSample) {
			dialogs->showOpenWaveDialog(nullptr, String(), Dialogs::LoadMultisample,
			                            Dialogs::DoNothing, true);
		} else if (item == UnloadSample) {
			if (!getSetting(WaveLoaded)) {
				showConsoleMsg("No wave file loaded!");
				return;
			}

			getObj(SampleUtils).unloadWav();

			getSetting(DrawWave) = false;
			getSetting(WaveLoaded) = false;

			getObj(GeneralControls).updateHighlights();

			getObj(Updater).update(UpdateSources::SourceAllButFX, Repaint);
		} else if (item == SaveAudioMeta) {
			//			fileMgr->saveWavePitchEnvelope();
		}

	  #if ! PLUGIN_MODE
		else if (item == ExitProgram) {
			getObj(MainAppWindow).closeButtonPressed();
		}
	  #endif
	} else if (topLevelMenuIndex == EditMenu) {
		if (item == UndoEdit) editWatcher->undo();
		else if (item == RedoEdit) editWatcher->redo();

		else if (item == SettingsDialog) {
			dialogs->showSettingsDialog();
		} else if (item == EraseVerts) {
			Interactor* itr = getObj(VertexPropertiesPanel).getCurrentInteractor();
			if (itr != nullptr) {
				itr->eraseSelected();
			}
		} else if (item == ExtrudeVerts) {
			Interactor* itr = getObj(VertexPropertiesPanel).getCurrentInteractor();
			if (itr != nullptr && itr->is3DInteractor()) {
				if (auto* i3d = dynamic_cast<Interactor3D*>(itr)) {
					i3d->extrudeVertices();
				}
			}
		} else if (item == DebugLogging) {
			getSetting(DebugLogging) ^= true;
		} else if (item >= NoteStart) {
			int midiNote = item - NoteStart;

			getObj(SampleUtils).updateMidiNoteNumber(midiNote);
		}
	} else if (topLevelMenuIndex == ViewMenu) {
		if (item == VertsOnHover) {
            VertexDisplayOptions(*repo).toggleHoverOnly();
			getObj(Updater).update(UpdateSources::SourceAll, Repaint);
        } else if (const auto* stage = ProcessingStagePresentation::forMenuId(item)) {
            WaveformViewState view(*repo);
            if (view.selectProcessingStage(stage->stage).changed) {
                info("view stage set to " << String(view.processingStage()) << "\n");
                doUpdate(SourceMorph);
            }
		} else if (item == WaveformWaterfall) {
			WaveformViewState view(*repo);
			view.setWaterfall(!view.waterfallEnabled());
			getObj(Waveform2D).repaint();
		} else if (item == DrawScales) {
            VertexDisplayOptions(*repo).toggleScales();
        } else if (WaveformViewState(*repo).selectTimeSurfaceStyle(item - TimeSurfaceFirst)) {
            editedSomething = true;
            getObj(Waveform3D).updateTimeSurfaceStyle();
            getObj(Updater).update(UpdateSources::SourceWaveform3D, Repaint);
        }

		/*
		else if(item == UseOpenGL)
		{
//			getSetting(UseOpenGL) ^= true;
			getObj(MainPanel).switchedRenderingMode(true);
		}
		*/

		else if (const auto* entry = VertexDisplayPresentation::pointSizeForMenuId(item)) {
            if (VertexDisplayOptions(*repo).selectPointSize(entry->scale).changed) {
				repo->resizeVertices();
				getObj(Updater).update(UpdateSources::SourceAll, Repaint);
			}
        } else if (const auto* entry = DetailReductionPresentation::forMenuId(item)) {
            if (WaveformViewState(*repo).selectDetailReduction(entry->factor).changed) {
                getObj(Updater).update(UpdateSources::SourceMorph, RestoreDetail);
            }
		} else if (item == InterpWaveCycles || item == WrapWaveCycles) {
			if (item == InterpWaveCycles)
				getSetting(InterpWaveCycles) ^= true;
			else
				getSetting(WrapWaveCycles) ^= true;

			if (getSetting(DrawWave))
				doUpdate(SourceMorph);
		}
    } else if (topLevelMenuIndex == AudioMenu) {
        CycleAudioOptions options(*repo);
        if (item == ModMatrix) {
            getObj(Dialogs).showModMatrix();
        } else if (item == Declick) {
            editedSomething = options.toggleDeclick();
        } else if (const auto* descriptor = AudioMenuPresentation::commandForMenuId(item);
                descriptor != nullptr && descriptor->bendRange != 0) {
            editedSomething = options.setPitchBendRange(descriptor->bendRange);
        } else if (item == DynamicEnvs) {
            getDocSetting(DynamicEnvelopes) ^= true;
            editedSomething = true;
        }
	} else if (topLevelMenuIndex == HelpMenu) {
		if (item == About) {
			getObj(Dialogs).showAboutDialog();
		} else if (item == Tour) {
			getObj(CycleTour).enter();
		} else if (item >= Tutorials) {
			int fileIndex = item - Tutorials;

			jassert(fileIndex < tutorials.size());

			File& file = tutorials.getReference(fileIndex);

			XmlDocument doc(file.loadFileAsString());
			std::unique_ptr<XmlElement> top = doc.getDocumentElement();

			if (doc.getLastParseError().isEmpty()) {
				getObj(CycleTour).readXML(top.get());
            } else {
                showCritical("Xml parse error: " + doc.getLastParseError());
			}
		}
	}

	if (editedSomething) {
		getObj(EditWatcher).setHaveEditedWithoutUndo(true);
	}
}

void SynthMenuBarModel::init() {
	miscGfx = &getObj(MiscGraphics);
	source = &getObj(SynthAudioSource);
	fileMgr = &getObj(FileManager);
	editWatcher = &getObj(EditWatcher);
	dialogs = &getObj(Dialogs);

	File tutorialDir(getObj(Directories).getTutorialDir());
	tutorialDir.findChildFiles(tutorials, File::findFiles, false, "*.xml");
}

void SynthMenuBarModel::triggerClick(int stage) {
	switch (stage) {
		case ViewStageA: menuItemSelected(ViewStageA, ViewMenu); break;
		case ViewStageB: menuItemSelected(ViewStageB, ViewMenu); break;
		case ViewStageC: menuItemSelected(ViewStageC, ViewMenu); break;
		case ViewStageD: menuItemSelected(ViewStageD, ViewMenu); break;
		default: break;
	}
}

EditableItem::EditableItem(String  name) : name(std::move(name)) {
}

void EditableItem::resized() {
}

void EditableItem::buttonClicked(Button* button) {
}

void EditableItem::getIdealSize(int& idealWidth, int& idealHeight) {
}
