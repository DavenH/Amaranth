#include <JuceHeader.h>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "UI/DialogLookAndFeel.h"

#include "App/Automation/CycleV2Automation.h"
#include "App/GraphDocumentReplacement.h"
#include "App/GraphFileHistory.h"
#include "App/LibraryFavorites.h"
#include "App/StandaloneAudioEngine.h"
#include "App/SpyMovieExport.h"
#include "UI/NodeWorkspace.h"
#include "UI/PresetBrowserPage.h"
#include "incl/JucePluginDefines.h"

using namespace juce;

class CycleV2Application : public JUCEApplication {
public:
    CycleV2Application() = default;

    const String getApplicationName() override { return JucePlugin_Name; }
    const String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const String& commandLine) override {
        const auto arguments = StringArray::fromTokens(commandLine, true);
        const int exportIndex = arguments.indexOf("--export-movie-job");
        if (exportIndex >= 0) {
            if (exportIndex + 1 >= arguments.size()) {
                setApplicationReturnValue(1);
                quit();
                return;
            }
            movieWorker = std::make_unique<CycleV2::SpyMovieExportWorker>(
                    File::getCurrentWorkingDirectory().getChildFile(arguments[exportIndex + 1].unquoted()));
            movieWorker->start();
            return;
        }
        Process::makeForegroundProcess();
        automationOptions = CycleV2::CycleV2Automation::parseCommandLine(commandLine);
        audioEngine = std::make_unique<CycleV2::StandaloneAudioEngine>();
        audioEngine->start();
        mainWindow = std::make_unique<MainWindow>(
                getApplicationName(), *audioEngine, automationOptions);
        mainWindow->setVisible(true);
        mainWindow->toFront(true);

        if (CycleV2::CycleV2Automation::hasAutomation(automationOptions)) {
            mainWindow->runAutomation(automationOptions);
        }
    }

    void shutdown() override {
        movieWorker = nullptr;
        mainWindow = nullptr;
        audioEngine = nullptr;
    }

    class MainWindow :
            public DocumentWindow
        ,   public MenuBarModel
        ,   public ApplicationCommandTarget {
    public:
        enum Command : CommandID {
            CommandOpenGraph = 0x3000,
            CommandImportWaveReference,
            CommandSaveGraph,
            CommandSaveGraphAs,
            CommandSpyRefreshOnRelease,
            CommandSpyRefreshLive,
            CommandToggleComparisonShelf,
            CommandSurfaceAppearance,
            CommandExportMovie
        };

        MainWindow(
                const String& name,
                CycleV2::StandaloneAudioEngine& audioEngine,
                const CycleV2::CycleV2Automation::Options& options) :
                DocumentWindow(name, Colour(0xff101318), allButtons)
            ,   applicationName(name)
            ,   properties(createProperties())
            ,   favorites(*properties, repositoryPresetDirectory())
            ,   fileHistory(*properties)
            ,   graphReplacement([this](const File& file) {
                    return openGraphFileUnchecked(file);
                })
            ,   agentPatternDirectory(CycleV2::CycleV2Automation::hasAutomation(options)
                        ? File::getSpecialLocation(File::tempDirectory).getChildFile(
                                "cycle-v2-agent-patterns-"
                                        + Uuid().toString().removeCharacters("{}"))
                        : File()) {
            setUsingNativeTitleBar(true);
            setResizable(true, true);
            workspace = new CycleV2::NodeWorkspace(audioEngine);

            setContentOwned(workspace, true);
            workspace->setGraphDocumentStateChangedCallback([this] {
                updateDocumentPresentation();
            });
            workspace->configurePresetSidebar(
                    { repositoryPresetDirectory(), defaultGraphDirectory(),
                            userPresetDirectory() },
                    [this](const File& file) { return requestOpenGraphFile(file); },
                    [this] { chooseOpenGraph(); },
                    [this] { createPresetFromCurrent(); },
                    &favorites);
            workspace->configurePatternLibrary(
                    repositoryPresetDirectory().getSiblingFile("patterns"),
                    agentPatternDirectory != File()
                            ? agentPatternDirectory
                            : File::getSpecialLocation(File::userApplicationDataDirectory)
                                    .getChildFile("Amaranth Audio/Cycle V2/Patterns"));

            commandManager.registerAllCommandsForTarget(this);
            addKeyListener(commandManager.getKeyMappings());
            setApplicationCommandManagerToWatch(&commandManager);
          #if JUCE_MAC
            MenuBarModel::setMacMainMenu(this);
          #else
            setMenuBar(this);
          #endif

            if (const auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
                setBounds(display->userArea);
            } else {
                centreWithSize(1280, 760);
            }
            updateDocumentPresentation();
        }

        ~MainWindow() override {
            if (presetChangePrompt != nullptr) {
                presetChangePrompt->setLookAndFeel(nullptr);
                presetChangePrompt->exitModalState(0);
                presetChangePrompt = nullptr;
            }
            if (workspace != nullptr) {
                workspace->setGraphDocumentStateChangedCallback({});
            }
          #if JUCE_MAC
            if (MenuBarModel::getMacMainMenu() == this) {
                MenuBarModel::setMacMainMenu(nullptr);
            }
          #else
            setMenuBar(nullptr);
          #endif
            removeKeyListener(commandManager.getKeyMappings());
            if (agentPatternDirectory != File()) {
                agentPatternDirectory.deleteRecursively();
            }
        }

        void closeButtonPressed() override {
            JUCEApplicationBase::quit();
        }

        void runAutomation(CycleV2::CycleV2Automation::Options options) {
            if (workspace == nullptr) {
                return;
            }

            automation = std::make_unique<CycleV2::CycleV2Automation>(*workspace, *this, std::move(options));
            automation->runScriptAsync();
        }

        StringArray getMenuBarNames() override {
            return { "File", "View" };
        }

        PopupMenu getMenuForIndex(int menuIndex, const String&) override {
            PopupMenu menu;

            if (menuIndex == 0) {
                menu.addCommandItem(&commandManager, CommandOpenGraph);
                menu.addCommandItem(&commandManager, CommandImportWaveReference);

                PopupMenu recentMenu;
                if (fileHistory.addRecentMenuItems(recentMenu) > 0) {
                    menu.addSubMenu("Open Recent", recentMenu);
                }

                menu.addSeparator();
                menu.addCommandItem(&commandManager, CommandSaveGraph);
                menu.addCommandItem(&commandManager, CommandSaveGraphAs);
                menu.addSeparator();
                menu.addCommandItem(&commandManager, CommandExportMovie);

                PopupMenu spyRefreshMenu;
                spyRefreshMenu.addCommandItem(
                        &commandManager,
                        CommandSpyRefreshOnRelease);
                spyRefreshMenu.addCommandItem(
                        &commandManager,
                        CommandSpyRefreshLive);
                menu.addSeparator();
                menu.addSubMenu("Spy Refresh", spyRefreshMenu);
            } else if (menuIndex == 1) {
                menu.addCommandItem(&commandManager, CommandToggleComparisonShelf);
                menu.addSeparator();
                menu.addCommandItem(&commandManager, CommandSurfaceAppearance);
            }

            return menu;
        }

        void menuItemSelected(int menuItemId, int) override {
            if (fileHistory.isRecentMenuItem(menuItemId)) {
                requestOpenGraphFile(fileHistory.fileForMenuItem(menuItemId));
            }
        }

        ApplicationCommandTarget* getNextCommandTarget() override {
            return nullptr;
        }

        void getAllCommands(Array<CommandID>& commands) override {
            commands.addArray({
                    CommandOpenGraph,
                    CommandImportWaveReference,
                    CommandSaveGraph,
                    CommandSaveGraphAs,
                    CommandSpyRefreshOnRelease,
                    CommandSpyRefreshLive,
                    CommandToggleComparisonShelf,
                    CommandSurfaceAppearance,
                    CommandExportMovie
            });
        }

        void getCommandInfo(CommandID commandID, ApplicationCommandInfo& result) override {
            switch (commandID) {
                case CommandOpenGraph:
                    result.setInfo("Open Preset...", "Open a Cycle V2 preset", "File", 0);
                    result.addDefaultKeypress('o', ModifierKeys::commandModifier);
                    break;

                case CommandImportWaveReference:
                    result.setInfo("Import Wave Reference...",
                            "Add audio to the shared comparison library", "File", 0);
                    break;

                case CommandExportMovie:
                    result.setInfo("Export Movie...", "Render the current preset and phrase as a Cyclogram movie", "File", 0);
                    break;

                case CommandSurfaceAppearance:
                    result.setInfo("Surface Appearance...", "Configure surface and waveform colours", "View", 0);
                    break;

                case CommandToggleComparisonShelf:
                    result.setInfo("Show Comparison Shelf",
                            "Expand or collapse wave references and pinned Spies",
                            "View", 0);
                    result.setActive(workspace != nullptr
                            && workspace->canShowComparisonShelf());
                    result.setTicked(workspace != nullptr
                            && workspace->isComparisonShelfVisible());
                    break;

                case CommandSaveGraph:
                    result.setInfo("Save Preset", "Save the current Cycle V2 preset", "File", 0);
                    result.addDefaultKeypress('s', ModifierKeys::commandModifier);
                    result.setActive(workspace != nullptr && workspace->isGraphDirty());
                    break;

                case CommandSaveGraphAs:
                    result.setInfo("Save Preset As...", "Save the current Cycle V2 preset to a new file", "File", 0);
                    result.addDefaultKeypress('s', ModifierKeys::commandModifier | ModifierKeys::shiftModifier);
                    break;

                case CommandSpyRefreshOnRelease:
                    result.setInfo(
                            "On Release",
                            "Refresh signal spies when an editing gesture finishes",
                            "File",
                            0);
                    result.setTicked(workspace != nullptr
                            && workspace->probeRefreshMode()
                                    == CycleV2::ProbeRefreshMode::OnGestureCommit);
                    break;

                case CommandSpyRefreshLive:
                    result.setInfo(
                            "Live",
                            "Refresh signal spies during editing gestures",
                            "File",
                            0);
                    result.setTicked(workspace != nullptr
                            && workspace->probeRefreshMode()
                                    == CycleV2::ProbeRefreshMode::LiveLatest);
                    break;

                default:
                    break;
            }
        }

        bool perform(const InvocationInfo& info) override {
            switch (info.commandID) {
                case CommandOpenGraph:
                    chooseOpenGraph();
                    return true;

                case CommandImportWaveReference:
                    workspace->importWaveReference();
                    return true;

                case CommandExportMovie:
                    workspace->showMovieExport();
                    return true;

                case CommandSurfaceAppearance:
                    workspace->showSurfaceAppearance();
                    return true;

                case CommandToggleComparisonShelf:
                    workspace->toggleComparisonShelf();
                    return true;

                case CommandSaveGraph:
                    saveGraph();
                    return true;

                case CommandSaveGraphAs:
                    chooseSaveGraphAs();
                    return true;

                case CommandSpyRefreshOnRelease:
                    setSpyRefreshMode(CycleV2::ProbeRefreshMode::OnGestureCommit);
                    return true;

                case CommandSpyRefreshLive:
                    setSpyRefreshMode(CycleV2::ProbeRefreshMode::LiveLatest);
                    return true;

                default:
                    return false;
            }
        }

    private:
        static std::unique_ptr<PropertiesFile> createProperties() {
            PropertiesFile::Options options;
            options.applicationName = "CycleV2";
            options.folderName = "Amaranth Audio/Cycle V2";
            options.filenameSuffix = ".settings";
            options.osxLibrarySubFolder = "Application Support";
            options.storageFormat = PropertiesFile::storeAsXML;
            return std::make_unique<PropertiesFile>(options);
        }

        File repositoryPresetDirectory() const {
          #if defined(CYCLE_V2_SOURCE_DIR)
            return File(CYCLE_V2_SOURCE_DIR).getChildFile("content").getChildFile("presets");
          #else
            return {};
          #endif
        }

        File userPresetDirectory() const {
            return File::getSpecialLocation(File::userApplicationDataDirectory)
                    .getChildFile("Amaranth Audio/Cycle V2/Presets");
        }

        File defaultGraphDirectory() const {
            File fallback = repositoryPresetDirectory();

            if (!fallback.isDirectory()) {
                fallback = File::getSpecialLocation(File::userDocumentsDirectory);
            }

            return fileHistory.initialOpenDirectory(fallback);
        }

        bool requestOpenGraphFile(const File& file) {
            if (workspace == nullptr) {
                return false;
            }

            const auto result = graphReplacement.request(file, workspace->isGraphDirty());
            if (result == CycleV2::GraphDocumentReplacement::RequestResult::DecisionRequired) {
                showUnsavedGraphPrompt();
            }
            return result == CycleV2::GraphDocumentReplacement::RequestResult::Replaced
                    || result == CycleV2::GraphDocumentReplacement::RequestResult::DecisionRequired;
        }

        bool openGraphFileUnchecked(const File& file) {
            if (file == File() || workspace == nullptr
                    || !workspace->loadGraphFromFile(file)) {
                return false;
            }

            currentGraphFile = file;
            fileHistory.recordOpened(file);
            updateDocumentPresentation();
            return true;
        }

        void showUnsavedGraphPrompt() {
            if (presetChangePrompt != nullptr) {
                presetChangePrompt->toFront(true);
                return;
            }
            const File file = workspace != nullptr ? workspace->graphFile() : File();
            const String graphName = file == File()
                    ? "Untitled"
                    : file.getFileNameWithoutExtension();
            auto* prompt = new Amaranth::StyledAlertWindow(
                    "Save Current Preset",
                    "Save changes to \"" + graphName
                            + "\" before opening another preset?",
                    this);
            presetChangePrompt = prompt;
            prompt->addButton("Save", 1, KeyPress(KeyPress::returnKey));
            prompt->addButton("Don't Save", 2);
            prompt->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
            prompt->enterModalState(true, ModalCallbackFunction::create([
                    safeThis = SafePointer<MainWindow>(this)](int result) {
                if (safeThis == nullptr) {
                    return;
                }
                safeThis->presetChangePrompt = nullptr;

                using Decision = CycleV2::GraphDocumentReplacement::Decision;
                const Decision decision = result == 1
                        ? Decision::Save
                        : result == 2
                                ? Decision::Discard
                                : Decision::Cancel;
                safeThis->resolveGraphReplacement(decision);
            }), true);
        }

        void resolveGraphReplacement(CycleV2::GraphDocumentReplacement::Decision decision) {
            const auto resolution = graphReplacement.resolve(decision);
            if (resolution != CycleV2::GraphDocumentReplacement::Resolution::SaveRequired) {
                return;
            }

            saveGraphForReplacement([safeThis = SafePointer<MainWindow>(this)](bool saved) {
                if (safeThis != nullptr) {
                    safeThis->graphReplacement.completeSave(saved);
                }
            });
        }

        bool saveGraphFile(const File& file) {
            if (file == File() || workspace == nullptr
                    || !workspace->saveGraphToFile(file)) {
                return false;
            }

            currentGraphFile = file;
            fileHistory.recordSaved(file);
            updateDocumentPresentation();
            return true;
        }

        void updateDocumentPresentation() {
            if (workspace == nullptr) {
                return;
            }

            const File file = workspace->graphFile();
            const String presetName = file == File()
                    ? "Untitled"
                    : file.getFileNameWithoutExtension();
            setName(applicationName + " - " + presetName
                    + (workspace->isGraphDirty() ? "*" : ""));
            commandManager.commandStatusChanged();
            menuItemsChanged();
        }

        void setSpyRefreshMode(CycleV2::ProbeRefreshMode mode) {
            if (workspace == nullptr) {
                return;
            }
            workspace->setProbeRefreshMode(mode);
            commandManager.commandStatusChanged();
            menuItemsChanged();
        }

        void chooseOpenGraph() {
            if (presetBrowserWindow != nullptr) {
                presetBrowserWindow->toFront(true);
                return;
            }

            auto* page = new CycleV2::PresetBrowserPage(
                    std::vector<File> { repositoryPresetDirectory(), defaultGraphDirectory(),
                            userPresetDirectory() },
                    [safeThis = SafePointer<MainWindow>(this)](const File& file) {
                        return safeThis != nullptr && safeThis->requestOpenGraphFile(file);
                    },
                    [safeThis = SafePointer<MainWindow>(this)] {
                        if (safeThis != nullptr) {
                            safeThis->chooseOpenGraphFile();
                            safeThis->closePresetBrowser();
                        }
                    },
                    [safeThis = SafePointer<MainWindow>(this)] {
                        if (safeThis != nullptr) {
                            safeThis->closePresetBrowser();
                        }
                    },
                    [safeThis = SafePointer<MainWindow>(this)] {
                        if (safeThis != nullptr && safeThis->workspace != nullptr) {
                            safeThis->workspace->togglePreviewPlayback();
                        }
                    },
                    [safeThis = SafePointer<MainWindow>(this)](
                            const File& file, const StringArray& tags) {
                        if (safeThis != nullptr && safeThis->workspace != nullptr) {
                            safeThis->workspace->refreshPresetSidebarRecord(file);
                            if (safeThis->currentGraphFile == file) {
                                safeThis->workspace->setCurrentPresetTags(tags);
                            }
                        }
                    },
                    &favorites, properties.get());
            page->onPackChanges = [safeThis = SafePointer<MainWindow>(this)](const auto& changes) {
                if (safeThis != nullptr && safeThis->workspace != nullptr) {
                    safeThis->workspace->getCanvas().applyPackChanges(changes);
                }
            };
            page->setSize(1180, 760);
            DialogWindow::LaunchOptions options;
            options.dialogTitle = "Preset Browser";
            options.dialogBackgroundColour = Colour(0xff111922);
            options.content.setOwned(page);
            options.componentToCentreAround = this;
            presetBrowserWindow = options.launchAsync();
            ModalComponentManager::getInstance()->attachCallback(presetBrowserWindow,
                    ModalCallbackFunction::create([safeThis = SafePointer<MainWindow>(this)](int) {
                        if (safeThis != nullptr && safeThis->workspace != nullptr) {
                            safeThis->workspace->refreshPresetSidebarFavorites();
                        }
                    }));
        }

        void closePresetBrowser() {
            if (presetBrowserWindow != nullptr) {
                presetBrowserWindow->exitModalState(0);
                presetBrowserWindow = nullptr;
            }
        }

        void chooseOpenGraphFile() {
            fileChooser = std::make_unique<FileChooser>(
                    "Open Cycle V2 preset",
                    defaultGraphDirectory(),
                    "*.cyclegraph");

            fileChooser->launchAsync(
                    FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                    [safeThis = SafePointer<MainWindow>(this)](const FileChooser& chooser) {
                        if (safeThis == nullptr) {
                            return;
                        }

                        const File file = chooser.getResult();
                        safeThis->requestOpenGraphFile(file);

                        safeThis->fileChooser = nullptr;
                    });
        }

        void saveGraph() {
            if (currentGraphFile == File()) {
                chooseSaveGraphAs();
                return;
            }

            saveGraphFile(currentGraphFile);
        }

        void saveGraphForReplacement(std::function<void(bool)> completion) {
            if (currentGraphFile == File()) {
                chooseSaveGraphAs(std::move(completion));
                return;
            }

            completion(saveGraphFile(currentGraphFile));
        }

        void createPresetFromCurrent() {
            const File directory = userPresetDirectory();
            if (directory.createDirectory().failed()) {
                AlertWindow::showMessageBoxAsync(
                        MessageBoxIconType::WarningIcon,
                        "Preset not created",
                        "The user preset folder could not be created.");
                return;
            }
            chooseSaveGraphAs(
                    [safeThis = SafePointer<MainWindow>(this)](bool saved) {
                        if (saved && safeThis != nullptr && safeThis->workspace != nullptr) {
                            safeThis->workspace->refreshPresetSidebarIndex();
                        }
                    },
                    directory.getChildFile("New Preset.cyclegraph"));
        }

        void chooseSaveGraphAs(
                std::function<void(bool)> completion = {},
                File suggestedFile = {}) {
            const File initialFile = suggestedFile != File()
                    ? suggestedFile
                    : currentGraphFile == File()
                            ? defaultGraphDirectory().getChildFile("Untitled.cyclegraph")
                            : currentGraphFile;
            fileChooser = std::make_unique<FileChooser>(
                    "Save Cycle V2 preset",
                    initialFile,
                    "*.cyclegraph");

            fileChooser->launchAsync(
                    FileBrowserComponent::saveMode
                            | FileBrowserComponent::canSelectFiles
                            | FileBrowserComponent::warnAboutOverwriting,
                    [safeThis = SafePointer<MainWindow>(this),
                     completion = std::move(completion)](const FileChooser& chooser) {
                        if (safeThis == nullptr) {
                            return;
                        }

                        File file = chooser.getResult();
                        bool saved = false;
                        if (file != File()) {
                            if (file.getFileExtension().isEmpty()) {
                                file = file.withFileExtension("cyclegraph");
                            }

                            saved = safeThis->saveGraphFile(file);
                        }
                        if (completion) {
                            completion(saved);
                        }

                        safeThis->fileChooser = nullptr;
                    });
        }

        const String applicationName;
        ApplicationCommandManager commandManager;
        std::unique_ptr<PropertiesFile> properties;
        CycleV2::LibraryFavorites favorites;
        CycleV2::GraphFileHistory fileHistory;
        CycleV2::GraphDocumentReplacement graphReplacement;
        File agentPatternDirectory;
        CycleV2::NodeWorkspace* workspace {};
        std::unique_ptr<CycleV2::CycleV2Automation> automation;
        std::unique_ptr<FileChooser> fileChooser;
        SafePointer<AlertWindow> presetChangePrompt;
        SafePointer<DialogWindow> presetBrowserWindow;
        File currentGraphFile;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
    };

private:
    CycleV2::CycleV2Automation::Options automationOptions;
    std::unique_ptr<CycleV2::StandaloneAudioEngine> audioEngine;
    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<CycleV2::SpyMovieExportWorker> movieWorker;
};

#ifndef BUILD_TESTING
    START_JUCE_APPLICATION(CycleV2Application)
    JUCE_MAIN_FUNCTION_DEFINITION
#endif
