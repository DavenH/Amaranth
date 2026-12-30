#include "Project/History.h"
#include "Project/JournalFile.h"

namespace Daw {

using namespace juce;

Result ProjectHistory::exportTo(const File& destination, Tree project, const String& selection,
        const EditJournal& journal) const {
    const auto library = index.getParentDirectory().getParentDirectory();
    if (destination.exists() || destination == library || destination.isAChildOf(library)
            || !destination.getParentDirectory().isDirectory()) {
        return Result::fail("Choose a new folder outside the local history library");
    }
    // Build a standalone library. Only the exported copy gains a checkpoint of unsaved edits.
    TemporaryFile staged(destination);
    const auto& folder = staged.getFile();
    ProjectHistory copy(folder, lineage);
    copy.records = records;
    copy.heads = heads;
    std::set<String> variations;
    for (const auto& record : records) {
        variations.insert(record["variation"]);
        auto result = storage(record).copySnapshot(record["snapshot"], lineage, copy.storage(record));
        if (result.failed()) {
            return result;
        }
    }
    const String active = project.getProperty("variation", "Main");
    variations.insert(active);
    for (const auto& variation : variations) {
        if (auto result = JournalFile::exportTo(library, folder, variation, journal); result.failed()) {
            return result;
        }
    }
    var point;
    if (auto result = copy.checkpoint(project, selection, active, {}, point); result.failed()) {
        return result;
    }
    if (auto result = copy.publish(point, project["name"]); result.failed()) {
        return result;
    }
    if (destination.exists() || !folder.moveFileTo(destination)) {
        return Result::fail("Cannot publish history export");
    }
    return Result::ok();
}

}
