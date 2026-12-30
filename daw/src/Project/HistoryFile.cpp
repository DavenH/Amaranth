#include "Project/HistoryFile.h"

namespace Daw::HistoryFile {

using namespace juce;

String digest(const String& text) {
    return SHA256(text.toRawUTF8(), text.getNumBytesAsUTF8()).toHexString();
}

File directory(const File& library, const String& projectId) {
    return library.getChildFile(digest(projectId));
}

Result read(const File& index, var& saved, String& generation, int limit) {
    if (!index.existsAsFile() || index.getSize() > limit) {
        return Result::fail("Cannot read project history");
    }
    const auto text = index.loadFileAsString();
    generation = digest(text);
    const auto json = text.substring(65);
    if (text.substring(64, 65) != "\n" || digest(json) != text.substring(0, 64)) {
        return Result::fail("Damaged project history");
    }
    saved = JSON::parse(json);
    return saved.isObject() ? Result::ok() : Result::fail("Invalid history document");
}

Result publish(const File& index, const var& document, String& generation, int limit) {
    const auto json = JSON::toString(document, true);
    const auto text = digest(json) + "\n" + json;
    if (text.getNumBytesAsUTF8() > limit) {
        return Result::fail("History index exceeds size limit");
    }
    // File locks may be process-scoped. Serialize the local recovery and command writers too.
    static CriticalSection publishing;
    const ScopedLock local(publishing);
    InterProcessLock lock("Strata-" + digest(document["projectId"].toString()));
    if (!lock.enter(0)) {
        return Result::fail("Project history is busy");
    }
    const ScopeGuard release { [&] { lock.exit(); } };
    if (index.exists() != generation.isNotEmpty()
            || (index.exists() && (index.getSize() > limit || digest(index.loadFileAsString()) != generation))) {
        return Result::fail("Project history changed in another session");
    }
    if (index.getParentDirectory().createDirectory().failed()) {
        return Result::fail("Cannot create history directory");
    }
    TemporaryFile temp(index);
    if (!temp.getFile().appendData(text.toRawUTF8(), text.getNumBytesAsUTF8())
            || temp.getFile().loadFileAsString() != text || !temp.overwriteTargetFileWithTemporary()) {
        return Result::fail("Cannot publish project history");
    }
    generation = digest(text);
    return Result::ok();
}

}
