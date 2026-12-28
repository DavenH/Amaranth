#pragma once

#include "JuceHeader.h"
#include <Obj/Ref.h>
#include <App/SingletonAccessor.h>
#include <UI/Presentation/VertexDisplayPresentation.h>

class MiscGraphics;
class Dialogs;
class FileManager;
class SynthAudioSource;
class EditWatcher;

class EditableItem :
    public PopupMenu::CustomComponent,
    public Button::Listener
{
public:
    explicit EditableItem(String name);
    void resized() override;
    void buttonClicked(Button* button) override;
    void getIdealSize (int& idealWidth, int& idealHeight) override;

private:
    TextButton saveButton;
    Label editor;

    String name;
};

class SynthMenuBarModel :
        public MenuBarModel
    ,	public SingletonAccessor
{
public:
    explicit SynthMenuBarModel(SingletonRepo* repo);

    ~SynthMenuBarModel() override = default;

    enum Menus {
        FileMenu,
        EditMenu,
        TransportMenu,
        ViewMenu,
        AudioMenu,
        HelpMenu
    };

    enum FileItem {
        NewFile = 1,
        OpenFile,
        SaveFile,
        SaveAsFile,
        RevertToSaved,
        LoadSample,
        LoadMultiSample,
        UnloadSample,
        SaveAudioMeta,

        ExitProgram
    };

    enum ViewItem {
        ShowSynth = 1,
        ShowBoth,
        ShowWave,

        VertsOnHover,
        VertsAlways,

        DepthCurrDim,
        DepthAllDim,
        DrawScales = VertexDisplayPresentation::scalesMenuId,

        ViewStageA,
        ViewStageB,
        ViewStageC,
        ViewStageD,

        WaveformWaterfall,
        UseOpenGL,
        UseLargerPoints,

        PointSize1x = VertexDisplayPresentation::pointSizeEntries[0].menuId,
        PointSize2x = VertexDisplayPresentation::pointSizeEntries[1].menuId,
        PointSize4x = VertexDisplayPresentation::pointSizeEntries[2].menuId,

        Reduction1x,
        Reduction3x,
        Reduction5x,

        InterpWaveCycles,
        WrapWaveCycles,
        TimeSurfaceFirst = 2000
    };

    enum EditItem {
        UndoEdit = 1,
        RedoEdit,
        EraseVerts,
        ExtrudeVerts,

        SettingsDialog,

        DebugLogging,
    };

    enum {
        NoteStart = 0x10000
    };

    enum AudioItem {
        ModMatrix = 1,
        Declick,
        BendRange2,
        BendRange6,
        BendRange12,

//		MapNull,
//		MapMod,
//		MapAft,
//		MapVelInv,
//		MapVel,

        DynamicEnvs,
    };

    enum HelpItem {
        About = 1,
        Help,
        Tour,
        Cheatsheet,
        Tutorials = 10,
    };

    /** This method must return a list of the names of the menus. */
    StringArray getMenuBarNames() override;
    PopupMenu getMenuForIndex(int topLevelMenuIndex, const String& menuName) override;
    void menuItemSelected(int item, int topLevelMenuIndex) override;
    void triggerClick(int stage);
    void init() override;

private:
    JUCE_LEAK_DETECTOR(SynthMenuBarModel)

    Ref<MiscGraphics> 		miscGfx;
    Ref<Dialogs>			dialogs;
    Ref<FileManager>		fileMgr;
    Ref<SynthAudioSource> 	source;
    Ref<EditWatcher>		editWatcher;

    Array<File> tutorials;
};
