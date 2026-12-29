#include "UserSettings.h"

namespace Daw {

using namespace juce;

File settingsDirectory(const File& appData) {
  #if JUCE_MAC
    return appData.getChildFile("Application Support/Strata");
  #else
    return appData.getChildFile("Strata");
  #endif
}

Result migrateSettings(const File& appData) {
    const auto legacy = appData.getChildFile("Amaranth DAW");
    if (!legacy.isDirectory() || legacy.isSymbolicLink()) {
        return Result::ok();
    }

    InterProcessLock migration("Strata-settings-migration");
    InterProcessLock::ScopedLockType lock(migration);
    if (!lock.isLocked()) {
        return Result::fail("Could not lock Strata settings for migration");
    }

    const auto target = settingsDirectory(appData);
    if (auto result = target.createDirectory(); result.failed()) {
        return result;
    }
    for (const auto& file : legacy.findChildFiles(File::findFiles, false)) {
        const auto destination = target.getChildFile(file.getFileName());
        if (!destination.exists() && !destination.isSymbolicLink() && !file.moveFileTo(destination)) {
            return Result::fail("Could not migrate " + file.getFullPathName());
        }
    }
    // Only remove an empty directory. Keep conflicting files for recovery.
    legacy.deleteFile();
    return Result::ok();
}

}
