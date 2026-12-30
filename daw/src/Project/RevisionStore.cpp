#include "Project/RevisionStore.h"
#include "Project/AudioAsset.h"

namespace Daw {

using namespace juce;

RevisionStore::RevisionStore(const File& directory, bool automatic) :
        objects(directory.getChildFile(automatic ? "automatic" : "objects"))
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

static Result protectRecording(const AudioAsset::Source& asset, const File& directory, String& name) {
    const File& source = asset.path;
    if (!asset.matches(source)) {
        return Result::fail("Recording missing or changed: " + source.getFileName());
    }
    const auto hash = SHA256(source).toHexString();
    name = hash + source.getFileExtension().toLowerCase();
    const auto target = directory.getChildFile(name);
    if (target.exists()) {
        return matchesDigest(target, hash) ? Result::ok() : Result::fail("Damaged history recording");
    }
    TemporaryFile temp(target);
    if (!source.copyFileTo(temp.getFile()) || !asset.matches(source)
            || !matchesDigest(temp.getFile(), hash) || !temp.overwriteTargetFileWithTemporary()) {
        return Result::fail("Cannot protect recording: " + source.getFileName());
    }
    return Result::ok();
}

RevisionStore::Capture::Capture(Tree project, const String& selection) :
        score(project, selection, true)
    ,   projectId(project["projectId"])
    ,   name(project["name"])
    ,   variation(project.getProperty("variation", "Main")) {
    for (auto track : project) {
        for (auto clip : track) {
            if (!isAudioClip(clip) && !clip.hasType("kitSample")) {
                continue;
            }
            const auto asset = AudioAsset::from(clip);
            const String path = clip["audioPath"];
            if (!asset || !File::isAbsolutePath(path) || asset->source().path != File(path)) {
                error = "Recording unavailable: " + path;
                return;
            }
            recordings.try_emplace(path, Recording { asset->id, asset->source() });
        }
    }
}

static std::vector<var> assetEntries(const var& document, const Identifier& property) {
    std::vector<var> entries;
    for (int i = 0; i < document["children"].size(); ++i) {
        const auto& track = document["children"][i];
        for (int j = 0; j < track["children"].size(); ++j) {
            const auto& item = track["children"][j];
            if (item.hasProperty(property)) {
                entries.push_back(item);
            }
        }
    }
    return entries;
}

Result RevisionStore::collect(const Capture& capture, String& manifest) {
    if (capture.recordings.empty()) {
        return Result::ok();
    }
    std::map<String, String> paths;
    for (const auto& [path, recording] : capture.recordings) {
        auto& cached = protectedAudio[recording.id];
        const auto existing = media.getChildFile(cached.name);
        if (cached.name.isEmpty() || !existing.existsAsFile() || existing.getLastModificationTime() != cached.modified
                || existing.getSize() != cached.bytes) {
            String name;
            if (auto result = protectRecording(recording.source, media, name); result.failed()) {
                return result;
            }
            const auto file = media.getChildFile(name);
            cached = { name, file.getLastModificationTime(), file.getSize() };
        }
        paths.emplace(path, cached.name);
    }
    var document;
    if (auto result = JSON::parse(manifest, document); result.failed()) {
        return result;
    }
    for (const auto& item : assetEntries(document, "audioPath")) {
        const auto it = paths.find(item["audioPath"].toString());
        if (it == paths.end()) {
            return Result::fail("Unknown recording path");
        }
        item.getDynamicObject()->setProperty("audioPath", it->second);
    }
    manifest = JSON::toString(document);
    return Result::ok();
}

static bool validRecordingName(const String& name) {
    const auto suffix = name.substring(64);
    return isDigest(name.substring(0, 64)) && suffix.startsWithChar('.')
            && suffix.substring(1).containsOnly("abcdefghijklmnopqrstuvwxyz0123456789");
}

Result RevisionStore::resolve(var& document) const {
    std::map<String, String> paths;
    for (const auto& item : assetEntries(document, "audioPath")) {
        const String name = item["audioPath"];
        auto [it, fresh] = paths.try_emplace(name);
        if (fresh) {
            const auto hash = name.substring(0, 64);
            if (!validRecordingName(name)) {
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
    return Result::ok();
}

Result RevisionStore::capture(Tree project, const String& selection, String& snapshot) {
    StringArray stored;
    return write(Capture(project, selection), snapshot, stored);
}

Result RevisionStore::write(const Capture& frozen, String& snapshot, StringArray& stored) {
    if (frozen.error.isNotEmpty()) {
        return Result::fail(frozen.error);
    }
    if (objects.createDirectory().failed() || media.createDirectory().failed()) {
        return Result::fail("Cannot create history directory");
    }
    String json = frozen.score.json();
    if (auto result = collect(frozen, json); result.failed()) {
        return result;
    }
    for (const auto& [id, data] : frozen.score.pluginStates()) {
        if (data.getSize() > ProjectSnapshot::stateLimit) {
            return Result::fail("Plugin state exceeds size limit");
        }
        String digest;
        if (auto result = store(data.getData(), data.getSize(), digest); result.failed()) {
            return result;
        }
        stored.add(digest);
    }
    if (json.getNumBytesAsUTF8() > ProjectSnapshot::manifestLimit) {
        return Result::fail("Project manifest exceeds size limit");
    }
    const auto result = store(json.toRawUTF8(), json.getNumBytesAsUTF8(), snapshot);
    if (result.wasOk()) {
        stored.add(snapshot);
    }
    return result;
}

int64 RevisionStore::objectBytes(const String& digest) const {
    return isDigest(digest) ? objects.getChildFile(digest).getSize() : 0;
}

void RevisionStore::pruneAutomatic(const std::set<String>& retained) const {
    if (objects.getFileName() != "automatic") {
        return;
    }
    for (const auto& file : objects.findChildFiles(File::findFiles, false)) {
        const auto name = file.getFileName();
        if (isDigest(name) && !retained.count(name)) {
            file.deleteFile();
        }
    }
}

Result RevisionStore::manifest(const String& snapshot, var& document) const {
    MemoryBlock data;
    if (auto result = load(snapshot, ProjectSnapshot::manifestLimit, data); result.failed()) {
        return result;
    }
    return JSON::parse(data.toString(), document);
}

// The destination is private staging space. Existing files were verified on first copy.
static bool copyObject(const File& source, const File& destination, const String& name) {
    const auto file = source.getChildFile(name);
    const auto target = destination.getChildFile(name);
    return target.existsAsFile() || (!file.isSymbolicLink() && file.copyFileTo(target)
            && matchesDigest(target, name.substring(0, 64)));
}

Result RevisionStore::copySnapshot(const String& snapshot, const String& projectId, const RevisionStore& destination) const {
    var document;
    if (auto result = manifest(snapshot, document); result.failed()) {
        return result;
    }
    if (document["projectId"] != projectId || !document["children"].isArray()
            || destination.objects.createDirectory().failed()
            || destination.media.createDirectory().failed()
            || !copyObject(objects, destination.objects, snapshot)) {
        return Result::fail("Cannot export project snapshot");
    }
    for (const auto& item : assetEntries(document, "state")) {
        const String digest = item["state"]["sha256"];
        if (!isDigest(digest) || !copyObject(objects, destination.objects, digest)) {
            return Result::fail("Cannot export plug-in state");
        }
    }
    for (const auto& item : assetEntries(document, "audioPath")) {
        const String name = item["audioPath"];
        if (!validRecordingName(name) || !copyObject(media, destination.media, name)) {
            return Result::fail("Cannot export recording");
        }
    }
    return Result::ok();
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
