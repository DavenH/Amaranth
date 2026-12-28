#include <App/AppConstants.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>

#include "Directories.h"

Directories::Directories(SingletonRepo* repo)
    : 	SingletonAccessor(repo, "Directories")
    , 	homeUrl("http://www.amaranthaudio.com")
    , 	loadedWave(String())
{
}


void Directories::init() {
    const auto configured = getObj(Settings).getProperty("ContentDir");
    contentDir = CyclePresetBrowserSettings::contentDirectory(configured);

    if (contentDir != configured) {
        if (!File(contentDir).exists()) {
            (void) File(contentDir).createDirectory();
        }

        getObj(Settings).setProperty("ContentDir", contentDir);
    }

    File presets(getPresetDir());

    if (!presets.exists()) {
        (void) presets.createDirectory();
    }

    File userPresets(getUserPresetDir());
    if (!userPresets.exists()) {
        (void) userPresets.createDirectory();
    }

    File userMesh(getUserMeshDir());

    if (!userMesh.exists()) {
        (void) userMesh.createDirectory();
    }

    getObj(AppConstants).setConstant(Constants::DocumentsDir, getPresetDir());
    getObj(AppConstants).setConstant(Constants::DocSettingsDir,
            CyclePresetBrowserSettings::preferencesFile().getFullPathName());

    jassert(! contentDir.isEmpty());
}

StringArray Directories::getPresetSearchDirs() const {
    const auto dirs = CyclePresetBrowserSettings::presetSearchDirectories(contentDir);
    DBG("Directories::getPresetSearchDirs -> " + dirs.joinIntoString(" | "));
    return dirs;
}

String Directories::getMeshDir() const {
    String path = contentDir;
    if (!path.endsWithChar(File::getSeparatorChar())) {
        path += File::getSeparatorString();
    }
    return path + "mesh" + File::getSeparatorString();
}

String Directories::getRepoMeshDir() const {
    File repoMeshDir = File(String(CYCLE_SOURCE_DIR)).getChildFile("content").getChildFile("mesh");

    if (!repoMeshDir.isDirectory()) {
        return {};
    }

    return repoMeshDir.getFullPathName() + File::getSeparatorString();
}

String Directories::getUserMeshDir() const {
    return getMeshDir() + "user" + File::getSeparatorString();
}

String Directories::getTutorialDir() const {
    String path = contentDir;
    if (!path.endsWithChar(File::getSeparatorChar())) {
        path += File::getSeparatorString();
    }
    return path + "tutorials" + File::getSeparatorString();
}
