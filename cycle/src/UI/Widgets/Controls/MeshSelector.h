#pragma once

#include <utility>
#include <vector>

#include <App/SingletonAccessor.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <UI/Layout/IDynamicSizeComponent.h>
#include <UI/MiscGraphics.h>
#include <Util/Util.h>

#include "HoverSelector.h"
#include "../../Panels/Console.h"
#include "../../../App/Directories.h"
#include "../../../App/MeshPresetCatalog.h"
#include "../../../App/MeshPresetSaveFile.h"
#include "../../Presentation/MeshSelectorPresentation.h"
#include "../../../UI/Widgets/Controls/MeshSelectionClient.h"

using namespace juce;

template<class MeshType> class MeshSelectionClient;
template<class MeshType> class MeshSelector;

template<class MeshType>
class SaveItem :
        public juce::Component
    ,	public Button::Listener
    ,	public Label::Listener
    ,	public Timer
    , 	public SingletonAccessor {
public:
    SaveItem(SingletonRepo* repo, String meshFolder, String extension, MeshSelector<MeshType>* selector,
             typename MeshSelectionClient<MeshType>::SaveAction saveAction = {}) :
            SingletonAccessor (repo, "SaveItem")
        ,   saveButton        ("Save")
        ,   nameEditor        ("Save editor")
        ,   folderEditor      ("Folder editor")
        ,   selector          (selector)
        ,   savePath          (getObj(Directories).getUserMeshDir() + meshFolder + File::getSeparatorChar())
        ,   extension         (std::move(extension))
        ,   saveAction        (std::move(saveAction)) {
        saveButton.addListener(this);

        addAndMakeVisible(&saveButton);
        addAndMakeVisible(&nameEditor);
        addAndMakeVisible(&folderEditor);

        Label* editors[] = { &nameEditor, &folderEditor };

        for(auto& editor : editors) {
            editor->setColour(Label::textColourId, 		Colour::greyLevel(0.95f));
            editor->setColour(Label::outlineColourId, 	Colour(180, 190, 240));
            editor->setWantsKeyboardFocus(true);
        }

        nameEditor.addListener(this);
        nameEditor.setEditable(true);
        nameEditor.setInterceptsMouseClicks(true, false);

        folderEditor.addListener(this);
        folderEditor.setEditable(true);
        folderEditor.setInterceptsMouseClicks(true, false);

    }

    void paint(Graphics& g) override {
        MiscGraphics& mg = getObj(MiscGraphics);
        Font font(*mg.getSilkscreen());
        g.setFont(font);

        getObj(MiscGraphics).drawShadowedText(g, "folder",	folderBounds.getX(), folderBounds.getY() + 2, font, 0.75f);
        getObj(MiscGraphics).drawShadowedText(g, "name", 	nameBounds.getX(), nameBounds.getY() + 2, font, 0.75f);
    }

    void setFolder(const String& str) {
        folderEditor.setText(str, dontSendNotification);
    }

    void resized() override {
        const auto frame = MeshSelectorPresentation::saveFrame(getWidth(), getHeight());
        saveButton.setBounds(frame.saveButton);
        nameBounds = frame.nameLabel;
        nameEditor.setBounds(frame.nameEditor);
        folderBounds = frame.folderLabel;
        folderEditor.setBounds(frame.folderEditor);
    }

    void buttonClicked(Button* button) override {
        jassert(button == &saveButton);

        const auto location = MeshPresetSaveFile::locate(savePath, folderEditor.getText(), nameEditor.getText(), extension);
        if (!location.hasName) {
            showImportant(MeshPresetSaveFile::errorMessage(MeshPresetSaveFile::Result::EmptyName));
            return;
        }
        if (saveAction) {
            SafePointer<SaveItem<MeshType>> safeThis(this);
            const auto action = saveAction;
            const auto result = action(folderEditor.getText(), nameEditor.getText());
            if (safeThis == nullptr) {
                return;
            }
            if (!result) {
                showCritical(result.error);
                return;
            }
        } else {
            const auto result = MeshPresetSaveFile::save(location, *selector->getCurrentClientMesh());
            if (result != MeshPresetSaveFile::Result::Saved) {
                showCritical(MeshPresetSaveFile::errorMessage(result));
                if (result == MeshPresetSaveFile::Result::DirectoryFailed) {
                    return;
                }
            }
        }

        Util::removeModalParent<CallOutBox>(this);
    }

    void labelTextChanged(Label* editor) override {
        const auto location = MeshPresetSaveFile::locate(savePath, folderEditor.getText(), nameEditor.getText(), extension);
        stopTimer();
        getObj(Console).write({}, IConsole::DefaultPriority);

        overwriteMessage = {};

        if (editor == &folderEditor) {
            if (!location.directory.exists()) {
                startTimer(300);
                overwriteMessage = "Will create directory " + location.folder;
            }
        } else if (editor == &nameEditor) {
            if (location.file.existsAsFile()) {
                startTimer(300);
                overwriteMessage = "Will overwrite " + location.folder + location.filename;
            }
        }
    }

    void timerCallback() override {
        if (overwriteMessage.isNotEmpty()) {
            showImportant(overwriteMessage);
        }

        stopTimer();
    }

private:
    TextButton saveButton;
    Label nameEditor;
    Label folderEditor;
    Rectangle<int> folderBounds;
    Rectangle<int> nameBounds;
    Ref<MeshSelector<MeshType> > selector;

    String overwriteMessage;
    String savePath;
    String extension;
    typename MeshSelectionClient<MeshType>::SaveAction saveAction;
};

template<class MeshType>
class MeshSelector :
        public HoverSelector
    ,	public IDynamicSizeComponent
    ,	public MultiTimer {
public:
    enum
    {
        MeshSave = 100,
        MeshOpen,
        MeshCopy,
        MeshPaste,
        MeshDouble,
        Cancel
    };

    enum
    {
        RevertTimer = 1
    };

    MeshSelector(SingletonRepo* repo,
                 MeshSelectionClient<MeshType>* client,
                 String extension,
                 bool horz,
                 bool saveAtTop,
                 bool updateMeshVersions = false,
                 bool meshDoubleApplic = true) :
            MeshSelector(repo, client, extension, extension, horz, saveAtTop, updateMeshVersions, meshDoubleApplic)
    {}

    MeshSelector(SingletonRepo* repo,
                 MeshSelectionClient<MeshType>* client,
                 const char* meshFolder,
                 const char* fileExtension,
                 bool horz,
                 bool saveAtTop,
                 bool updateMeshVersions = false,
                 bool meshDoubleApplic = true) :
            MeshSelector(repo, client, String(meshFolder), String(fileExtension), horz, saveAtTop, updateMeshVersions, meshDoubleApplic)
    {}

    MeshSelector(SingletonRepo* repo,
                 MeshSelectionClient<MeshType>* client,
                 String meshFolder,
                 String fileExtension,
                 bool horz,
                 bool saveAtTop,
                 bool updateMeshVersions = false,
                 bool meshDoubleApplic = true) :
            HoverSelector     (repo, 4, 0, horz)
        ,   ignoreMouseExit   (false)
        ,   saveAtTop         (saveAtTop)
        ,   updateMeshVersion (updateMeshVersions)
        ,   meshDoubleApplic  (meshDoubleApplic)
        ,   meshFolder        (std::move(meshFolder))
        ,   fileExtension     (std::move(fileExtension))
        ,   client            (client)
        ,   oldMesh           (nullptr)
        ,   catalog           (this->fileExtension, updateMeshVersions) {
        jassert(client != nullptr);
    }

    void populateMenu() override {
        SafePointer<MeshSelector<MeshType>> safeThis(this);
        oldMesh = nullptr;
        destroyMeshes();
        if (safeThis == nullptr) {
            return;
        }
        callbacks.clear();
        catalog.open(meshPresetCatalogRoots(getObj(Directories), meshFolder), fileExtension, updateMeshVersion);
        menu.clear();
        if (saveAtTop) {
            addNonSelectionItems(menu, saveAtTop);
        }
        appendCatalogItems(menu, catalog.items());
        if (!saveAtTop) {
            addNonSelectionItems(menu, saveAtTop);
        }
    }

    void addNonSelectionItems(PopupMenu& menu, bool atTop) {
        if (!atTop) {
            menu.addSeparator();
        }

        const bool paste = client->canPasteMesh(getObj(MeshLibrary));
        for (const auto& command : MeshSelectorPresentation::commands(meshDoubleApplic, paste)) {
            menu.addItem(command.id, command.label, command.enabled, false, Image());
        }

        if (atTop) {
            menu.addSeparator();
        }
    }

    bool addFilesInDirectory(const File& child, PopupMenu& subMenu) {
        auto directory = catalog.appendDirectory(child);
        appendCatalogItems(subMenu, directory.items);
        return directory.filesFound;
    }

    ~MeshSelector() override {
        destroyMeshes();
    }

    void destroyMeshes() {
        SafePointer<MeshSelector<MeshType>> safeThis(this);
        client->retirePreview();
        if (safeThis != nullptr) {
            catalog.clear();
        }
    }

    void itemWasSelected(int itemId) override {
        switch (itemId) {
            case MeshSave: {
                auto saveAction = client->captureSaveAction();
                if (saveAction) {
                    SafePointer<MeshSelector<MeshType>> safeThis(this);
                    saveAction = [safeThis, action = std::move(saveAction)](const String& folder, const String& name) {
                        return safeThis != nullptr ? action(folder, name)
                                : MeshPresetSaveFile::Outcome { false, "The selected mesh is no longer available.", {} };
                    };
                }
                auto saveItem = std::make_unique<SaveItem<MeshType>>(repo, meshFolder, fileExtension, this, std::move(saveAction));
                saveItem->setFolder(client->getDefaultFolder());
                saveItem->setSize(180, 50);

                CallOutBox& box = CallOutBox::launchAsynchronously(
                    std::unique_ptr<juce::Component>(std::move(saveItem)),
                    juce::Component::getScreenBounds(),
                    nullptr
                );
                box.setArrowSize(8.f);

                break;
            }
            case MeshCopy: {
                client->copyMesh(getObj(MeshLibrary));
                return;
            }
            case MeshPaste: {
                client->pasteMesh(getObj(MeshLibrary));
                return;
            }

            case MeshDouble: {
                client->doubleMeshAndEndPreview(oldMesh);
                return;
            }

            case Cancel: {
                revert();
                break;
            }
            default: {
                jassert(itemId > 0);

                if (itemId <= 0) {
                    return;
                }

                auto mesh = catalog.readSelection(itemId);
                if (mesh == nullptr) {
                    return;
                }
                SafePointer<MeshSelector<MeshType>> safeThis(this);
                auto selectionClient = client;
                const bool clientRetiresMesh = client->retiresReplacedMesh();
                selectionClient->selectMesh(mesh.release());
                if (safeThis == nullptr) {
                    return;
                }

                if (oldMesh != nullptr) {
                    if (!clientRetiresMesh) {
                        oldMesh->destroy();
                        delete oldMesh;
                    }
                    oldMesh = nullptr;
                }

                ignoreMouseExit = true;
            }
        }
    }

    bool itemIsSelection(int id) override {
        return ! (id == MeshSave || id == MeshOpen || id == MeshCopy || id == Cancel || id == MeshPaste);
    }

    void prepareForPopup() override {
        SafePointer<MeshSelector<MeshType>> safeThis(this);
        populateMenu();
        if (safeThis == nullptr) {
            return;
        }
        client->prepareForPopup();
        if (safeThis == nullptr) {
            return;
        }
        setOriginalMesh(client->getCurrentMesh());

        jassert(oldMesh != nullptr);
    }

    void revert() override {
        if (oldMesh != nullptr) {
            client->previewMeshEnded(oldMesh);
        }
    }

    void mouseOverItem(int itemIndex) override {
        ignoreMouseExit = false;
        stopTimer(RevertTimer);

        if (auto* mesh = catalog.preview(itemIndex)) {
            client->previewMesh(mesh);
        }
    }

    void mouseLeftItem(int itemIndex) override {
        if (!ignoreMouseExit) {
            startTimer(RevertTimer, 50);
        }
    }

    void timerCallback(int id) override {
        if (id == RevertTimer) {
            stopTimer(RevertTimer);
            revert();
        }
    }

    void setBoundsDelegate(int x, int y, int w, int h) override { juce::Component::setBounds(x, y, w, h); 			}
    MeshType* getCurrentClientMesh()							{ return client->getCurrentMesh(); 	}
    void setOriginalMesh(MeshType* oldMesh)						{ this->oldMesh = oldMesh; 			}

    int getExpandedSize() const override						{ return 22; 						}
    int getCollapsedSize() const override						{ return 22; 						}
    int getYDelegate() override									{ return juce::Component::getY(); 					}
    int getXDelegate() override									{ return juce::Component::getX(); 					}
    bool isVisibleDlg() const override 							{ return juce::Component::isVisible(); 				}
    void setVisibleDlg(bool isVisible) override 				{ juce::Component::setVisible(isVisible); 			}
    Rectangle<int> getBoundsInParentDelegate() const override {
        return Rectangle<int>(juce::Component::getX(), juce::Component::getY(), 25, 25);
    }
private:
    void appendCatalogItems(PopupMenu& destination, const std::vector<MeshPresetCatalogItem>& items) {
        for (const auto& item : items) {
            switch (item.kind) {
                case MeshPresetCatalogItem::Kind::Entry: {
                    const auto* entry = catalog.find(item.id);
                    auto* callback = new SelectorCallback(item.id, entry->file.getFullPathName(), this);
                    callbacks.add(callback);
                    destination.addCustomItem(item.id, *callback, 200, 30, true, nullptr, item.label);
                    break;
                }
                case MeshPresetCatalogItem::Kind::Separator:
                    destination.addSeparator();
                    break;
                case MeshPresetCatalogItem::Kind::Category: {
                    PopupMenu category;
                    appendCatalogItems(category, item.children);
                    destination.addSubMenu(item.label, category, true, Image(), false);
                    break;
                }
            }
        }
    }

    bool ignoreMouseExit;
    bool saveAtTop;
    bool updateMeshVersion;
    bool meshDoubleApplic;

    String meshFolder;
    String fileExtension;
    OwnedArray<SelectorCallback> callbacks;

    Ref<MeshSelectionClient<MeshType>> client;
    MeshType* oldMesh;
    MeshPresetCatalog<MeshType> catalog;

    JUCE_LEAK_DETECTOR(MeshSelector)
};
