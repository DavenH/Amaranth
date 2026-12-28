#pragma once

#include <functional>
#include <stack>
#include <utility>
#include <vector>

#include <Obj/Ref.h>
#include "JuceHeader.h"
#include "CyclePresetFileCommands.h"
#include "../UI/Dialogs/QualityDialog.h"

using std::vector;
using std::stack;

class MainPanel;
class EditWatcher;
class PitchedSample;

class Dialogs :
		public SingletonAccessor
	,	public Timer
{
public:
	enum DialogSaveId	 { DialogCancel, DialogSave, DialogDontSave };
	enum OpenWaveInvoker { PresetSource, DialogSource };

	enum PostModalAction
	{
		DoNothing
	,	Shutdown
	,	LoadPresetItem
	,	LoadEmptyPreset
	,	ShowOpenPresetDialog
	,	ShowSavePresetDialog
	,	SavePreset
	,	ModelIRWave
	,	LoadIRWave
	,	LoadMultisample
	,
	};

	enum PitchAlgos
	{
		AlgoYin = 1,
		AlgoSwipe
	};


	explicit Dialogs(SingletonRepo* repo);

	~Dialogs() override = default;

  #if ! PLUGIN_MODE
	void showAudioSettings();
  #endif

	void init() override;
	void launchHelp();
	void promptForSaveModally(const std::function<void(bool)>& completionCallback);
	void promptForSaveApplicably(PostModalAction action);
    void handleNextPendingModalAction();
	void showAboutDialog();
	void showDebugPopup();
	void showDeviceErrorApplicably();
	void showModMatrix();
	void showOpenPresetDialog();
	void showOutputPopup();
	void showPresetBrowserModal();
	void showPresetSaveAsDialog(std::function<void(bool)> completion = {});
    void showSettingsDialog();
	void showQualityOptions();
	void showSamplePlacer();
	void timerCallback() override;
	void addPendingAction(PostModalAction action) { pendingModalActions.push(action); }
    using WaveSourceLoader = std::function<int(const String&)>;

    void showOpenWaveDialog(WaveSourceLoader loadSource, const String& subDir, int actionContext,
                            PostModalAction postAction = DoNothing, bool forDirectory = false);
    // Delete the destination-pointer overloads with the remaining legacy tour/dialog callers.
    // They retain source compatibility, not raw decoder ownership or a second load policy.
    void showOpenWaveDialog(PitchedSample* legacyDestination, const String& subDir, int actionContext,
                            PostModalAction postAction = DoNothing, bool forDirectory = false);

    static void getSizeFromSetting(int sizeEnum, int& width, int& height);

    struct WaveOpenData {
        WaveOpenData(Dialogs* ops, WaveSourceLoader loadSource,
                     int actionContext, PostModalAction postAction) :
                actionContext (actionContext)
            ,   ops           (ops)
            ,   postAction    (postAction)
            ,   loadSource    (std::move(loadSource)) {
        }

        WaveOpenData(Dialogs* ops, PitchedSample*, int actionContext, PostModalAction postAction) :
                WaveOpenData(ops, WaveSourceLoader {}, actionContext, postAction) {
        }

        int actionContext;
        File audioFile;
        Dialogs* ops;
        PostModalAction postAction;
        WaveSourceLoader loadSource;
    };

	static void saveCallback(int returnId, SingletonRepo* repo);
	static void openWaveCallback(int returnId, WaveOpenData data);
	static void openPresetCallback(int returnId, const File& currentFile, Dialogs* ops);

private:
    void completePresetSaveAs(CyclePresetFileCommands::SaveAsDefaults defaults,
                             CyclePresetFileCommands::Request request, PostModalAction continuation,
                             std::function<void(bool)> completion);
    void performPostModalAction(PostModalAction action);
	bool handleSaveAction(int menuResult);
	void createAlertSaveWindow();
	String getPresetSaveAction();

	Ref<MainPanel> mainPanel;
	Ref<EditWatcher> watcher;
	stack<PostModalAction> pendingModalActions;

	std::unique_ptr<WildcardFileFilter> fileFilter;
	std::unique_ptr<FileChooserDialogBox> fileLoader;
	std::unique_ptr<FileBrowserComponent> fileBrowser;
	std::unique_ptr<FileChooser> nativeFileChooser;
};
