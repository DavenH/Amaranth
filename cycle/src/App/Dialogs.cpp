#include <array>

#include <UI/IConsole.h>

#if PLUGIN_MODE && defined(JUCE_WINDOWS)
#include "../Util/WinHeader.h"
#endif

#include <Algo/Pitch/PitchTracker.h>
#include <App/AppConstants.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <UI/Widgets/IconButton.h>
#include <UI/Presentation/AboutPresentation.h>
#include <UI/Presentation/FileMenuPresentation.h>
#include <UI/Presentation/SettingsPresentation.h>
#include <UI/Presentation/VisualSettingsPresentation.h>
#include <Util/Util.h>
#include <App/Doc/Document.h>
#include <App/Doc/DocumentDetails.h>

#include "CycleAudioDeviceOptions.h"
#include "CycleVisualOptions.h"
#include "Dialogs.h"
#include "Directories.h"
#include "FileManager.h"

#include "../Audio/Effects/IrModeller.h"

#include "../UI/Dialogs/FileChooser.h"
#include "../UI/Dialogs/PresetPage.h"
#include "../UI/Dialogs/HelpDialog.h"
#include "../UI/Panels/Console.h"
#include "../UI/Panels/PlayerComponent.h"
#include "../UI/Effects/IrModellerUI.h"
#include "../UI/Panels/MainPanel.h"
#include "../UI/Panels/ModMatrixPanel.h"
#include "../Util/CycleEnums.h"
#include <Definitions.h>

Dialogs::Dialogs(SingletonRepo* repo) :
        SingletonAccessor(repo, "Dialogs") {
}

class LightPopup : public DocumentWindow {
public:
    LightPopup(const String &title, const Colour &colour, int requiredButtons, bool addToDesktop)
            : DocumentWindow(title, colour, requiredButtons, addToDesktop) {
    }

    void closeButtonPressed() override {
        this->removeFromDesktop();
        delete this;
    }

    [[nodiscard]] int getDesktopWindowStyleFlags() const override {
        return ComponentPeer::windowIsTemporary |
               ComponentPeer::windowHasTitleBar |
               ComponentPeer::windowHasCloseButton;
    }
};

class CycleSettingsComponent :
        public Component
    ,   public Button::Listener
    ,   public ComboBox::Listener
    ,   public SingletonAccessor {
public:
    explicit CycleSettingsComponent(SingletonRepo* repo) :
            SingletonAccessor (repo, "CycleSettingsComponent")
        ,   visualOptions     (*repo)
        ,   tabs              (TabbedButtonBar::TabsAtTop) {
        setOpaque(true);
        addAndMakeVisible(tabs);

      #if ! PLUGIN_MODE
        const auto audioFacts = CycleAudioDeviceOptions::standaloneSelectorFacts();
        auto* audioSettingsComp = new AudioDeviceSelectorComponent(*(getObj(AudioHub).getAudioDeviceManager()),
                audioFacts.minInputs, audioFacts.maxInputs, audioFacts.minOutputs, audioFacts.maxOutputs,
                audioFacts.midiInputs, audioFacts.midiOutput, audioFacts.stereoPairs, audioFacts.hideAdvanced);
        tabs.addTab("Audio", Colour::greyLevel(0.08f), audioSettingsComp, true);
      #endif

        const auto visualFacts = visualOptions.facts();
        visualPanel = new Component();
        addSectionLabel(visualEditingLabel, VisualSettingsPresentation::editingTitle, visualPanel);
        addSettingButton(snapButton, VisualSettingsPresentation::labels[0], visualFacts.snapMode == 1);
        addSettingButton(collisionButton, VisualSettingsPresentation::labels[1], visualFacts.collisionDetection == 1);
        addSettingButton(realtimeUpdateButton, VisualSettingsPresentation::labels[2], visualFacts.updateGfxRealtime == 1);
        addSectionLabel(visualInputLabel, VisualSettingsPresentation::inputTitle, visualPanel);
        addSettingButton(selectWithRightButton, VisualSettingsPresentation::labels[3], visualFacts.selectWithRight == 1);
        addSettingButton(nativeDialogsButton, VisualSettingsPresentation::labels[4], visualFacts.nativeDialogs == 1);
        visualPanel->setSize(560, 280);
        tabs.addTab(VisualSettingsPresentation::tabLabel, Colour::greyLevel(0.08f), visualPanel, true);

        pitchPanel = new Component();
        pitchAlgoLabel.setText("Tracking algorithm", dontSendNotification);
        pitchAlgoLabel.setJustificationType(Justification::centredLeft);
        pitchAlgoLabel.setColour(Label::textColourId, labelColour());
        pitchAlgoBox.addItem("Auto", PitchAlgorithmAuto);
        pitchAlgoBox.addItem("YIN", PitchAlgorithmYin);
        pitchAlgoBox.addItem("Swipe", PitchAlgorithmSwipe);
        pitchAlgoBox.setSelectedId(getPitchAlgorithmId(), dontSendNotification);
        pitchAlgoBox.addListener(this);
        pitchTipLabel.setText("Tip: right-click a MIDI key to set the sample's fundamental pitch.",
                              dontSendNotification);
        pitchTipLabel.setJustificationType(Justification::centredLeft);
        pitchTipLabel.setColour(Label::textColourId, labelColour());
        pitchPanel->addAndMakeVisible(pitchAlgoLabel);
        pitchPanel->addAndMakeVisible(pitchAlgoBox);
        pitchPanel->addAndMakeVisible(pitchTipLabel);
        pitchPanel->setSize(560, 280);
        tabs.addTab("Sample", Colour::greyLevel(0.08f), pitchPanel, true);

        getObj(QualityDialog).updateSelections();
        tabs.addTab("Quality", Colour::greyLevel(0.08f), &getObj(QualityDialog), false);

        setSize(SettingsPresentation::declaredWidth, SettingsPresentation::declaredHeight);
    }

    void resized() override {
        tabs.setBounds(getLocalBounds());
        layoutVisualPanel();
        layoutPitchPanel();
    }

    void paint(Graphics& g) override {
        g.fillAll(panelColour());

        for (auto* panel : { visualPanel, pitchPanel }) {
            if (panel != nullptr) {
                Graphics::ScopedSaveState saveState(g);
                g.reduceClipRegion(panel->getBounds());
                g.setOrigin(panel->getPosition());
                g.fillAll(panelColour());
            }
        }
    }

    void buttonClicked(Button* button) override {
        if (button == &snapButton) {
            visualOptions.setSnapToGrid(snapButton.getToggleState());
        } else if (button == &collisionButton) {
            visualOptions.setPreventLineCollisions(collisionButton.getToggleState());
        } else if (button == &realtimeUpdateButton) {
            visualOptions.setUpdateGraphicsDuringDrags(realtimeUpdateButton.getToggleState());
        } else if (button == &selectWithRightButton) {
            visualOptions.setSelectWithRightClick(selectWithRightButton.getToggleState());
        } else if (button == &nativeDialogsButton) {
            visualOptions.setNativeFileDialogs(nativeDialogsButton.getToggleState());
        }
    }

    void comboBoxChanged(ComboBox* box) override {
        if (box == &pitchAlgoBox) {
            switch (pitchAlgoBox.getSelectedId()) {
                case PitchAlgorithmAuto:   getSetting(PitchAlgo) = PitchAlgos::AlgoAuto;  break;
                case PitchAlgorithmYin:    getSetting(PitchAlgo) = PitchAlgos::AlgoYin;   break;
                case PitchAlgorithmSwipe:  getSetting(PitchAlgo) = PitchAlgos::AlgoSwipe; break;
                default: break;
            }
        }
    }

private:
    enum PitchAlgorithmItem {
        PitchAlgorithmAuto = 1,
        PitchAlgorithmYin,
        PitchAlgorithmSwipe
    };

    static Colour panelColour() { return Colour::greyLevel(0.075f); }
    static Colour labelColour() { return Colour::greyLevel(0.76f); }
    static Colour sectionColour() { return Colour::greyLevel(0.88f); }

    void addSectionLabel(Label& label, const String& text, Component* panel) {
        label.setText(text, dontSendNotification);
        label.setJustificationType(Justification::centredLeft);
        label.setFont(FontOptions(15.0f, Font::bold));
        label.setColour(Label::textColourId, sectionColour());
        panel->addAndMakeVisible(label);
    }

    void addSettingButton(ToggleButton& button, const String& text, bool selected) {
        button.setButtonText(text);
        button.setToggleState(selected, dontSendNotification);
        button.setColour(ToggleButton::textColourId, labelColour());
        button.setColour(ToggleButton::tickColourId, Colours::orange);
        button.setColour(ToggleButton::tickDisabledColourId, Colour::greyLevel(0.58f));
        button.addListener(this);
        visualPanel->addAndMakeVisible(button);
    }

    int getPitchAlgorithmId() {
        switch ((int) getSetting(PitchAlgo)) {
            case PitchAlgos::AlgoYin:   return PitchAlgorithmYin;
            case PitchAlgos::AlgoSwipe: return PitchAlgorithmSwipe;
            case PitchAlgos::AlgoAuto:
            default:                    return PitchAlgorithmAuto;
        }
    }

    void layoutVisualPanel() {
        if (visualPanel == nullptr) {
            return;
        }

        const auto frame = VisualSettingsPresentation::layout(visualPanel->getLocalBounds());
        visualEditingLabel.setBounds(frame.editing);
        visualInputLabel.setBounds(frame.input);
        const std::array<ToggleButton*, 5> buttons { &snapButton, &collisionButton, &realtimeUpdateButton,
                &selectWithRightButton, &nativeDialogsButton };
        for (std::size_t index = 0; index < buttons.size(); ++index) {
            buttons[index]->setBounds(frame.controls[index]);
        }
    }

    void layoutPitchPanel() {
        if (pitchPanel == nullptr) {
            return;
        }

        Rectangle<int> r = pitchPanel->getLocalBounds().reduced(24, 20);
        Rectangle<int> row = r.removeFromTop(32);
        pitchAlgoLabel.setBounds(row.removeFromLeft(170));
        row.removeFromLeft(12);
        pitchAlgoBox.setBounds(row.removeFromLeft(180));

        r.removeFromTop(18);
        pitchTipLabel.setBounds(r.removeFromTop(44));
    }

    CycleVisualOptions visualOptions;
    TabbedComponent tabs;
    Component* visualPanel = nullptr;
    Component* pitchPanel = nullptr;

    ToggleButton snapButton;
    ToggleButton collisionButton;
    ToggleButton realtimeUpdateButton;
    ToggleButton selectWithRightButton;
    ToggleButton nativeDialogsButton;

    Label visualEditingLabel;
    Label visualInputLabel;

    Label pitchAlgoLabel;
    Label pitchTipLabel;
    ComboBox pitchAlgoBox;
};

void Dialogs::init() {
    watcher = &getObj(EditWatcher);

    int width = -1, height = -1;
    getSizeFromSetting(getSetting(WindowSize), width, height);
}

void Dialogs::showPresetSaveAsDialog(std::function<void(bool)> completion) {
    String presetStr("*.");
    String ext = getStrConstant(DocumentExt);

    presetStr += ext;

    const auto defaults = getObj(CyclePresetFileCommands).saveAsDefaults();
    PostModalAction continuation = DoNothing;
    if (!pendingModalActions.empty()) {
        continuation = pendingModalActions.top();
        pendingModalActions.pop();
    }

    String presetsStr("Presets");
    fileFilter = std::make_unique<WildcardFileFilter>(presetStr, String(), presetsStr);
    auto browser = std::make_unique<FileBrowserComponent>(
            FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                | FileBrowserComponent::warnAboutOverwriting,
            defaults.initialFile, fileFilter.get(), nullptr);

    auto* dialogBox = new FileChooserDialog("Save Preset", String(), std::move(browser),
                                            true, Colour::greyLevel(0.08f), defaults.details);

    dialogBox->showAsync([this, dialogBox, defaults, continuation, completion = std::move(completion)](bool ok) mutable {
        if (!ok) {
            if (completion) {
                completion(false);
            }
            return;
        }
        CyclePresetFileCommands::Request request {
            dialogBox->getSelectedFile(), dialogBox->getAuthorBoxContent(),
            dialogBox->getPackBoxContent(), dialogBox->getTagsBoxContent(), {} };
        if (request.selectedFile.existsAsFile()) {
            request.overwriteApproved = request.selectedFile;
        }
        completePresetSaveAs(defaults, std::move(request), continuation, std::move(completion));
    });
}

void Dialogs::completePresetSaveAs(CyclePresetFileCommands::SaveAsDefaults defaults,
        CyclePresetFileCommands::Request request, PostModalAction continuation, std::function<void(bool)> completion) {
    const auto result = getObj(CyclePresetFileCommands).saveAs(defaults, request);
    if (result.status == CyclePresetFileCommands::Result::Status::NeedsOverwrite) {
        request.overwriteApproved = result.file;
        AlertWindow::showOkCancelBox(AlertWindow::WarningIcon, "Overwrite Preset",
                "A preset named \"" + result.file.getFileName() + "\" already exists. Overwrite it?",
                "Overwrite", "Cancel", mainPanel,
                ModalCallbackFunction::create([this, defaults = std::move(defaults), request = std::move(request),
                        continuation, completion = std::move(completion)](int accepted) mutable {
                    if (accepted != 0) {
                        completePresetSaveAs(std::move(defaults), std::move(request), continuation, std::move(completion));
                    } else if (completion) {
                        completion(false);
                    }
                }));
        return;
    }
    if (result) {
        if (result.newFile) {
            getObj(PresetPage).addItem(getObj(Document).getDetails());
        }
        watcher->reset();
        watcher->update();
        performPostModalAction(continuation);
    } else {
        showCritical(result.error);
    }
    if (completion) {
        completion(static_cast<bool>(result));
    }
}

void Dialogs::showDeviceErrorApplicably() {
    String deviceError = getObj(AudioHub).getDeviceErrorAndReset();

    if (deviceError.isNotEmpty()) {
        auto* window = new AlertWindow("Problem Opening Audio Device",
                                              "Another application is probably using the audio driver -- "
                                              "select a different audio driver (Edit > audio settings) "
                                              "or close the other audio application.\n",
                                              AlertWindow::WarningIcon, mainPanel);
        window->setAlwaysOnTop(true);
        window->addButton("Okay", DialogCancel, KeyPress(KeyPress::escapeKey));
        window->enterModalState(true, nullptr, true);
    }
}

void Dialogs::showOpenWaveDialog(PitchedSample*, const String& subDir,
                                 int actionContext, PostModalAction postAction,
                                 bool forDirectory) {
    showOpenWaveDialog(WaveSourceLoader {}, subDir, actionContext, postAction, forDirectory);
}

void Dialogs::showOpenWaveDialog(WaveSourceLoader loadSource, const String& subDir,
                                 int actionContext, PostModalAction postAction,
                                 bool forDirectory) {
    WaveOpenData data(this, std::move(loadSource), actionContext, postAction);
    String filter("*.wav;*.aiff;*.aif;*.ogg;*.flac;*.mp3");

    String lastWaveDirectory = getObj(Directories).getLastWaveDirectory();

    if (lastWaveDirectory.isEmpty()) {
        lastWaveDirectory = getObj(PresetPage).getWavDirectory();
    }

    const bool useNativeChooser = CycleVisualOptions(*repo).useNativeChooser(forDirectory);
    nativeFileChooser = std::make_unique<FileChooser>("Open Audio File", lastWaveDirectory, filter, useNativeChooser);

    int openFlags = FileBrowserComponent::openMode;
    if (forDirectory) {
        openFlags |= FileBrowserComponent::canSelectDirectories;
    } else {
        openFlags |= FileBrowserComponent::canSelectFiles;
    }

    nativeFileChooser->launchAsync(openFlags, [data](const FileChooser& chooser) mutable {
        data.audioFile = chooser.getResult();

        if (data.audioFile.exists() || data.audioFile.isDirectory()) {
            Dialogs::openWaveCallback(DialogSave, data);
        } else {
            Dialogs::openWaveCallback(DialogCancel, data);
        }
    });
}

void Dialogs::showOpenPresetDialog() {
    String lastPresetDirectory = getObj(Directories).getLastPresetDir();

    if (lastPresetDirectory.isEmpty()) {
        lastPresetDirectory = getObj(Directories).getRepoPresetDir();

        if (lastPresetDirectory.isEmpty()) {
            lastPresetDirectory = getObj(Directories).getPresetDir();
        }
    }

    const bool useNativeChooser = CycleVisualOptions(*repo).useNativeChooser(false);
    nativeFileChooser = std::make_unique<FileChooser>("Open " + getStrConstant(ProductName) + " Preset",
                                        lastPresetDirectory, "*." + getStrConstant(DocumentExt), useNativeChooser);

    nativeFileChooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                   [this](const FileChooser& chooser) {
                                       const File selected = chooser.getResult();

                                       if (selected.existsAsFile()) {
                                           openPresetCallback(DialogSave, selected, this);
                                       } else {
                                           openPresetCallback(DialogCancel, File(), this);
                                       }
                                   });
}

#if !PLUGIN_MODE
void Dialogs::showAudioSettings() {
    showSettingsDialog();
}
#endif

void Dialogs::showSettingsDialog() {
    auto* settingsComp = new CycleSettingsComponent(repo);
    Component::SafePointer<Component> focusTarget(mainPanel.get());

    DialogWindow::LaunchOptions options;
    options.dialogTitle = SettingsPresentation::title;
    options.content.setOwned(settingsComp);
    options.componentToCentreAround = mainPanel;
    options.dialogBackgroundColour = Colour::greyLevel(0.08f);
    options.escapeKeyTriggersCloseButton = true;
    options.resizable = true;
    options.useBottomRightCornerResizer = true;

    DialogWindow* window = options.create();
    window->enterModalState(true, ModalCallbackFunction::create([focusTarget](int) {
        MessageManager::callAsync([focusTarget] {
            if (focusTarget != nullptr && focusTarget->isShowing()) {
                focusTarget->grabKeyboardFocus();
            }
        });
    }), true);
}

void Dialogs::showQualityOptions() {
    if (QualityDialog* qd = &getObj(QualityDialog)) {
        qd->updateSelections();
        DialogWindow::showDialog("Quality Options", qd, mainPanel, Colour::greyLevel(0.1f), true);
    }
}

void Dialogs::showModMatrix() {
    auto &matrix = getObj(ModMatrixPanel);
    matrix.selfSize();
    matrix.setPendingFocusGrab(true);

    matrix.addToDesktop(ComponentPeer::windowIsTemporary);
    matrix.setAlwaysOnTop(true);

    Rectangle<int> rect = Util::withSizeKeepingCentre<int>(getObj(MainPanel).getBounds(),
                                                           matrix.getWidth(), matrix.getHeight());

    matrix.setTopLeftPosition(rect.getX(), rect.getY());
    matrix.setVisible(true);
}

void Dialogs::showSamplePlacer() {
//	getObj(SamplePlacer).setSize(600, 800);
//	DialogWindow::showDialog("Sample Placer", &getObj(SamplePlacer), mainPanel, Colour::greyLevel(0.1f), true);
}

void Dialogs::showOutputPopup() {}
void Dialogs::showDebugPopup() {}

void Dialogs::launchHelp() {
    const String &homeUrl = getObj(Directories).getHomeUrl();
    URL url(homeUrl + "/help/");

    url.launchInDefaultBrowser();
}

void Dialogs::showAboutDialog() {
    auto* help = new HelpDialog(repo);

    help->setSize(AboutPresentation::width, AboutPresentation::height);
    help->addToDesktop(ComponentPeer::windowIsTemporary);
    help->setAlwaysOnTop(true);

    Rectangle<int> rect = Util::withSizeKeepingCentre<int>(getObj(MainPanel).getBounds(),
                                                           help->getWidth(), help->getHeight());

    help->setTopLeftPosition(rect.getX(), rect.getY());
    help->setVisible(true);
}

String Dialogs::getPresetSaveAction() {
    return FileMenuPresentation::saveAction(getObj(FileManager).canSaveOverCurrentPreset());
}

void Dialogs::promptForSaveModally(const std::function<void(bool)>& completionCallback) {
    progressMark

    if (! watcher->getHaveEdited()) {
        DBG("Dialogs::promptForSaveModally haven't edited");
        completionCallback(true);
        return;
    }

    String saveAction(getPresetSaveAction());


    AlertWindow::showYesNoCancelBox(
        AlertWindow::QuestionIcon,
        FileMenuPresentation::saveTitle,
        FileMenuPresentation::saveMessage,
        saveAction, FileMenuPresentation::dontSaveLabel, FileMenuPresentation::cancelLabel,
        mainPanel,
        ModalCallbackFunction::create([this, completionCallback](int choice) {
            if (choice == DialogSave) {
                if (getObj(FileManager).canSaveOverCurrentPreset()) {
                    completionCallback(static_cast<bool>(getObj(FileManager).saveCurrentPreset()));
                } else {
                    showPresetSaveAsDialog(completionCallback);
                }
            } else {
                completionCallback(choice == DialogDontSave);
            }
        }));
}

void Dialogs::promptForSaveApplicably(PostModalAction action) {
    pendingModalActions.push(action);

    if (watcher->getHaveEdited()) {
        auto* window = new AlertWindow(FileMenuPresentation::saveTitle,
                                       FileMenuPresentation::saveMessage,
                                       AlertWindow::QuestionIcon, mainPanel);
        window->setAlwaysOnTop(true);

        String saveAction(getPresetSaveAction());

        window->addButton(saveAction, DialogSave);
        window->addButton(FileMenuPresentation::dontSaveLabel, DialogDontSave);
        window->addButton(FileMenuPresentation::cancelLabel, DialogCancel, KeyPress(KeyPress::escapeKey));

        window->enterModalState(true, ModalCallbackFunction::create(saveCallback, repo.get()), true);
    } else {
        saveCallback(DialogDontSave, repo);
    }
}

void Dialogs::showPresetBrowserModal() {
    cout << "Showing preset browser\n";
    bool playerView = false;

  #if PLUGIN_MODE
    playerView = getSetting(WindowSize) == WindowSizes::PlayerSize;
  #endif

    getObj(PresetPage).setSize(800, 600);
    getObj(PresetPage).refresh();

    juce::Component* c = mainPanel;
    if (playerView) {
        c = &getObj(PlayerComponent);
    }

    startTimer(30);
    DialogWindow::showDialog("Preset Browser", &getObj(PresetPage), c,
                             Colour::greyLevel(0.08f), true, true, true);

    getObj(MainPanel).resetTabToWaveform();
}

void Dialogs::getSizeFromSetting(int sizeEnum, int &width, int &height) {
    float factor = 1.f;

    switch (sizeEnum) {
        case WindowSizes::SmallSize:
            factor = 0.6f;
            break;
        case WindowSizes::MedSize:
            factor = 0.8f;
            break;
        case WindowSizes::FullSize:
            factor = formatSplit(1.f, 0.95f);
            break;

        case WindowSizes::PlayerSize: {
            width = 540;
            height = 110;

            return;
        }
        default:
            break;
    }

    auto* primaryDisplay = Desktop::getInstance().getDisplays().getPrimaryDisplay();

    if (primaryDisplay == nullptr) {
        width = 1280;
        height = 800;
        return;
    }

    Rectangle<int> screenArea = primaryDisplay->userArea;

  #if !PLUGIN_MODE
    screenArea.removeFromBottom(25);
  #endif

    float aspect = screenArea.getHeight() / float(screenArea.getWidth());

    width = jlimit(960, 1920, int(factor * screenArea.getWidth()));
    height = jlimit(720, 1200, int(factor * aspect * screenArea.getWidth()));
}

void Dialogs::saveCallback(int returnId, SingletonRepo* repo) {
    auto& dialogs = getObj(Dialogs);
    if (returnId == DialogSave) {
        const auto result = getObj(FileManager).saveCurrentPreset();
        if (result.status == CyclePresetFileCommands::Result::Status::NeedsSaveAs) {
            return;
        }
        if (result) {
            dialogs.handleNextPendingModalAction();
        } else if (!dialogs.pendingModalActions.empty()) {
            dialogs.pendingModalActions.pop();
        }
    } else if (returnId == DialogCancel) {
        if (!dialogs.pendingModalActions.empty()) {
            dialogs.pendingModalActions.pop();
        }
    } else {
        dialogs.handleNextPendingModalAction();
    }
}

struct AsyncPresetDialog : public CallbackMessage {
    explicit AsyncPresetDialog(Dialogs* ops) : ops(ops) { post(); }
    void messageCallback() override { ops->showOpenPresetDialog(); }
    Dialogs* ops;
};

struct AsyncSaveasDialog : public CallbackMessage {
    explicit AsyncSaveasDialog(Dialogs* ops) : ops(ops) { post(); }
    void messageCallback() override { ops->showPresetSaveAsDialog(); }
    Dialogs* ops;
};

void Dialogs::handleNextPendingModalAction() {
    if (pendingModalActions.empty()) {
        return;
    }

    PostModalAction action = pendingModalActions.top();
    pendingModalActions.pop();
    performPostModalAction(action);
}

void Dialogs::performPostModalAction(PostModalAction action) {
    switch (action) {
        case LoadPresetItem:
            getObj(PresetPage).loadPendingItem();
            break;

        case LoadEmptyPreset:
            getObj(FileManager).openFactoryPreset("Empty");
            break;

        case ShowOpenPresetDialog:
            new AsyncPresetDialog(this);
            break;

        case ShowSavePresetDialog:
            new AsyncSaveasDialog(this);
            break;

        case DoNothing:
        default:
            break;
    }
}

void Dialogs::openWaveCallback(int returnId, WaveOpenData data) {
    if (returnId == DialogCancel) {
        return;
    }

    Dialogs* ops = data.ops;
    SingletonRepo* repo = ops->getSingletonRepo();

    File currentFile = data.audioFile;
    File parentFile = currentFile.getParentDirectory();
    String filename = currentFile.getFullPathName();

    if (ops->fileLoader != nullptr) {
        getObj(MainPanel).removeChildComponent(ops->fileLoader.get());
    }

    if (data.actionContext == DialogActions::TrackPitchAction) {
        getObj(PresetPage).setWavDirectory(parentFile.getFullPathName());
        getObj(Directories).setLastWaveDirectory(parentFile.getFullPathName());
    } else if (data.actionContext == DialogActions::LoadMultisample) {
        getObj(Directories).setLastWaveDirectory(currentFile.getFullPathName());
    }

    if (filename.isNotEmpty()) {
        if (data.actionContext == DialogActions::TrackPitchAction ||
            data.actionContext == DialogActions::LoadMultisample) {
            getObj(Directories).setLoadedWave(filename);
            getObj(FileManager).openWave(currentFile, DialogSource);
        } else if (data.actionContext == DialogActions::LoadImpulse) {

            // Legacy tour data has no loader; it shares the same engine command as the IR buttons.
            const int result = data.loadSource ? data.loadSource(filename) : getObj(IrModeller).loadWaveSource(filename);

            if (result >= 0) {
                if (data.postAction == LoadIRWave) {
                    getObj(IrModellerUI).loadWaveFile();
                } else if (data.postAction == ModelIRWave) {
                    getObj(IrModellerUI).modelLoadedWave();
                }
            } else {
                getObj(Console).write("Failed to load audio file", IConsole::DefaultPriority);
            }
        }
    }

    ops->fileLoader = nullptr;
    ops->fileFilter = nullptr;
    ops->nativeFileChooser = nullptr;
    ops->fileBrowser = nullptr;
}

void Dialogs::openPresetCallback(int returnId, const File &currentFile, Dialogs* ops) {
    if (returnId == DialogCancel) {
        return;
    }

    File parentFile = currentFile.getParentDirectory();
    String filename = currentFile.getFullPathName();

    SingletonRepo* repo = ops->getSingletonRepo();
    getObj(Directories).setLastPresetDir(parentFile.getFullPathName());

    if (ops->fileLoader != nullptr) {
        getObj(MainPanel).removeChildComponent(ops->fileLoader.get());
    }

    if (filename.isNotEmpty()) {
        getObj(FileManager).openPreset(currentFile);
    }

    ops->fileLoader = nullptr;
    ops->fileFilter = nullptr;
    ops->nativeFileChooser = nullptr;
    ops->fileBrowser = nullptr;
}

bool Dialogs::handleSaveAction(int menuResult) {
    switch (menuResult) {
        case DialogCancel:
            return false;

        case DialogSave:
            return static_cast<bool>(getObj(FileManager).saveCurrentPreset());

        case DialogDontSave:
            return true;

        default:
            throw std::invalid_argument("Dialogs::promptForSaveModally");
    }
}

void Dialogs::timerCallback() {
    getObj(PresetPage).grabSearchFocus();
    stopTimer();
}
