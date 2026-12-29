#include "Project/RevisionStore.h"
#include "Project/AudioAsset.h"

namespace Daw {

using namespace juce;

RevisionStore::RevisionStore(const File& directory) :
        objects(directory.getChildFile("objects"))
    ,   media(directory.getChildFile("media")) {}

static bool isDigest(const String& value) {
    return value.length() == 64 && value.containsOnly("0123456789abcdef");
}

static bool matchesDigest(const File& file, const String& digest) {
    FileInputStream input(file);
    if (!input.openedOk()) {
        return false;
    }
    const auto actual = SHA256(input).toHexString();
    return input.getStatus().wasOk() && input.getPosition() == file.getSize() && actual == digest;
}

Result RevisionStore::store(const void* data, size_t size, String& digest) const {
    digest = SHA256(data, size).toHexString();
    const auto destination = objects.getChildFile(digest);
    if (destination.exists()) {
        return matchesDigest(destination, digest) ? Result::ok() : Result::fail("Damaged history object");
    }
    TemporaryFile temp(destination);
    if (!temp.getFile().create().wasOk() || !temp.getFile().appendData(data, size)
            || !matchesDigest(temp.getFile(), digest) || !temp.overwriteTargetFileWithTemporary()) {
        return Result::fail("Cannot store history object");
    }
    return Result::ok();
}

Result RevisionStore::load(const String& digest, int limit, MemoryBlock& data) const {
    if (!isDigest(digest)) {
        return Result::fail("Invalid history reference");
    }
    FileInputStream input(objects.getChildFile(digest));
    if (!input.openedOk() || input.getTotalLength() > limit
            || (int64) input.readIntoMemoryBlock(data, limit + 1) != input.getTotalLength()
            || input.getStatus().failed() || SHA256(data).toHexString() != digest) {
        return Result::fail("Missing or damaged history object");
    }
    return Result::ok();
}

static Result protectRecording(Tree clip, const File& directory, String& name) {
    const auto asset = AudioAsset::from(clip);
    const File source(clip["audioPath"].toString());
    if (!asset || !asset->matches(source)) {
        return Result::fail("Recording missing or changed: " + source.getFileName());
    }
    const auto hash = SHA256(source).toHexString();
    name = hash + source.getFileExtension().toLowerCase();
    const auto target = directory.getChildFile(name);
    if (target.exists()) {
        return matchesDigest(target, hash) ? Result::ok() : Result::fail("Damaged history recording");
    }
    TemporaryFile temp(target);
    if (!source.copyFileTo(temp.getFile()) || !asset->matches(source)
            || !matchesDigest(temp.getFile(), hash) || !temp.overwriteTargetFileWithTemporary()) {
        return Result::fail("Cannot protect recording: " + source.getFileName());
    }
    return Result::ok();
}

Result RevisionStore::collect(Tree project, ProjectSnapshot::Recordings& paths) {
    for (auto track : project) {
        for (auto clip : track) {
            if (!isAudioClip(clip) && !clip.hasType("kitSample")) {
                continue;
            }
            const auto asset = AudioAsset::from(clip);
            const String path = clip["audioPath"];
            if (!asset || !File::isAbsolutePath(path)) {
                return Result::fail("Recording unavailable: " + path);
            }
            auto& name = paths[path];
            auto& cached = protectedAudio[asset->id];
            if (cached.name.isNotEmpty()) {
                const auto file = media.getChildFile(cached.name);
                if (file.existsAsFile() && file.getLastModificationTime() == cached.modified && file.getSize() == cached.bytes) {
                    name = cached.name;
                    continue;
                }
            }
            if (auto result = protectRecording(clip, media, name); result.failed()) {
                return result;
            }
            const auto file = media.getChildFile(name);
            cached = { name, file.getLastModificationTime(), file.getSize() };
        }
    }
    return Result::ok();
}

Result RevisionStore::resolve(var& document) const {
    std::map<String, String> paths;
    for (int i = 0; i < document["children"].size(); ++i) {
        const auto& track = document["children"][i];
        for (int j = 0; j < track["children"].size(); ++j) {
            const auto& item = track["children"][j];
            if (!item.hasProperty("audioPath")) {
                continue;
            }
            const String name = item["audioPath"];
            auto [it, fresh] = paths.try_emplace(name);
            if (fresh) {
                const auto hash = name.substring(0, 64);
                const auto suffix = name.substring(64);
                if (!isDigest(hash) || !suffix.startsWithChar('.')
                        || !suffix.substring(1).containsOnly("abcdefghijklmnopqrstuvwxyz0123456789")) {
                    return Result::fail("Invalid recording reference");
                }
                const auto file = media.getChildFile(name);
                if (!AudioAsset::accepts(file) || !matchesDigest(file, hash)) {
                    return Result::fail("Missing or damaged history recording");
                }
                it->second = file.getFullPathName();
            }
            item.getDynamicObject()->setProperty("audioPath", it->second);
        }
    }
    return Result::ok();
}

Result RevisionStore::capture(Tree project, const String& selection, String& snapshot) {
    if (objects.createDirectory().failed() || media.createDirectory().failed()) {
        return Result::fail("Cannot create history directory");
    }
    ProjectSnapshot::Recordings paths;
    if (auto result = collect(project, paths); result.failed()) {
        return result;
    }
    const ProjectSnapshot frozen(project, selection, &paths);
    for (const auto& [id, data] : frozen.pluginStates()) {
        if (data.getSize() > ProjectSnapshot::stateLimit) {
            return Result::fail("Plugin state exceeds size limit");
        }
        String digest;
        if (auto result = store(data.getData(), data.getSize(), digest); result.failed()) {
            return result;
        }
    }
    const auto& json = frozen.json();
    if (json.getNumBytesAsUTF8() > ProjectSnapshot::manifestLimit) {
        return Result::fail("Project manifest exceeds size limit");
    }
    return store(json.toRawUTF8(), json.getNumBytesAsUTF8(), snapshot);
}

Result RevisionStore::manifest(const String& snapshot, var& document) const {
    MemoryBlock data;
    if (auto result = load(snapshot, ProjectSnapshot::manifestLimit, data); result.failed()) {
        return result;
    }
    return JSON::parse(data.toString(), document);
}

Result RevisionStore::read(const String& snapshot, Tree& project) const {
    var document;
    if (auto result = manifest(snapshot, document); result.failed()) {
        return result;
    }
    if (auto result = resolve(document); result.failed()) {
        return result;
    }
    Tree restored;
    auto status = ProjectSnapshot::restore(document, restored, [&](Tree slot, const String& digest) {
        if (digest.isEmpty()) {
            return Result::ok();
        }
        MemoryBlock state;
        auto result = load(digest, ProjectSnapshot::stateLimit, state);
        if (result.wasOk()) {
            slot.setProperty("state", var(std::move(state)), nullptr);
        }
        return result;
    });
    if (status.failed()) {
        return status;
    }
    for (auto track : restored) {
        for (auto clip : track) {
            if ((isAudioClip(clip) || clip.hasType("kitSample")) && !AudioAsset::from(clip)) {
                return Result::fail("History recording cannot be decoded");
            }
        }
    }
    project = restored;
    return Result::ok();
}

}
