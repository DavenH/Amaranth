#include "Project/AudioAsset.h"
#include "Project/Project.h"

namespace Daw {

using namespace juce;

var describe(Tree node) {
    var result = object({ { "kind", node.getType().toString() } });
    auto* out = result.getDynamicObject();
    for (int i = 0; i < node.getNumProperties(); ++i) {
        const auto key = node.getPropertyName(i);
        if (key != Identifier("state") && key != Identifier("decodedAudio")) {
            out->setProperty(key, node[key]);
        }
    }
    Array<var> entries;
    for (auto child : node) {
        entries.add(describe(child));
    }
    if (!entries.isEmpty()) {
        out->setProperty("children", entries);
    }
    return result;
}

static String entryName(Tree slot) {
    const String id = slot["id"];
    return "states/" + String::toHexString(id.toRawUTF8(), id.getNumBytesAsUTF8(), 0) + ".bin";
}

Result saveProject(Tree project, const File& file, const String& selection) {
    TemporaryFile temp(file);
    ZipFile::Builder archive;
    auto manifest = describe(project);
    if (selection.isNotEmpty()) {
        manifest.getDynamicObject()->setProperty("selectedClip", selection);
    }
    const String json = JSON::toString(manifest);
    archive.addEntry(new MemoryInputStream(json.toRawUTF8(), json.getNumBytesAsUTF8(), true),
            5, "manifest.json", Time::getCurrentTime());
    for (auto track : project) {
        for (auto slot : track) {
            if (auto* data = slot["state"].getBinaryData()) {
                archive.addEntry(new MemoryInputStream(*data, true), 5, entryName(slot), Time::getCurrentTime());
            }
        }
    }
    {
        FileOutputStream out(temp.getFile());
        if (!out.openedOk() || !archive.writeToStream(out, nullptr)) {
            return Result::fail("Cannot write project");
        }
        out.flush();
        if (out.getStatus().failed()) {
            return out.getStatus();
        }
    }
    return temp.overwriteTargetFileWithTemporary() ? Result::ok() : Result::fail("Cannot replace project");
}

static Tree decode(const var& item, int depth) {
    const auto kind = item["kind"].toString();
    if (!item.isObject() || kind.isEmpty() || depth > 2) {
        return {};
    }
    Tree result(kind);
    for (auto& pair : item.getDynamicObject()->getProperties()) {
        if (pair.name != Identifier("kind") && pair.name != Identifier("children")
                && pair.name != Identifier("state") && pair.name != Identifier("decodedAudio")) {
            result.setProperty(pair.name, pair.value, nullptr);
        }
    }
    if (item.hasProperty("children") && !item["children"].isArray()) {
        return {};
    }
    if (auto* list = item["children"].getArray()) {
        for (auto& child : *list) {
            auto node = decode(child, depth + 1);
            if (!node.isValid()) {
                return {};
            }
            result.appendChild(node, nullptr);
        }
    }
    return result;
}

static Result restoreLinks(Tree track) {
    std::map<String, Tree> patterns;
    for (auto clip : track) {
        if (!clip.hasType("clip") || !clip.hasProperty("patternId")) {
            continue;
        }
        const auto id = clip["patternId"];
        if (!id.isString() || id.toString().isEmpty()) {
            return Result::fail("Invalid pattern ID");
        }
        auto [it, first] = patterns.emplace(id.toString(), clip);
        if (first) {
            continue;
        }
        if (laneOf(clip) != laneOf(it->second)) {
            return Result::fail("Linked clips must be in the same lane");
        }
        for (auto key : { "notes", "cc", "swing", "humanize", "timingSeed" }) {
            if (!clip.hasProperty(key) && !it->second.hasProperty(key)) {
                continue;
            }
            const auto source = it->second[key];
            if (JSON::toString(source) != JSON::toString(clip[key])) {
                return Result::fail("Conflicting events in linked clips");
            }
            clip.setProperty(key, source, nullptr);
        }
    }
    return Result::ok();
}

Result readProject(const File& file, Tree& project) {
    ZipFile archive(file);
    auto* manifest = archive.getEntry("manifest.json");
    if (!manifest || manifest->uncompressedSize > 64000000) {
        return Result::fail("Invalid manifest");
    }
    std::unique_ptr<InputStream> input(archive.createStreamForEntry(*manifest));
    if (!input) {
        return Result::fail("Unreadable manifest");
    }
    auto root = decode(JSON::parse(*input), 0);
    auto status = validate(root);
    if (status.failed()) {
        return status;
    }
    for (auto track : root) {
        if (auto restored = restoreLinks(track); restored.failed()) {
            return restored;
        }
        const int originalCount = track.getNumChildren();
        for (int i = 0; i < originalCount; ++i) {
            auto clip = track.getChild(i);
            if (clip.hasType("clip")) {
                separateControllers(clip, nullptr);
            }
        }
        for (auto slot : track) {
            if (auto* entry = archive.getEntry(entryName(slot))) {
                std::unique_ptr<InputStream> stream(archive.createStreamForEntry(*entry));
                MemoryBlock state;
                if (!stream || entry->uncompressedSize > 256000000
                        || (int64) stream->readIntoMemoryBlock(state) != entry->uncompressedSize) {
                    return Result::fail("Invalid plugin state");
                }
                slot.setProperty("state", var(state), nullptr);
            }
        }
    }
    if (auto migrated = validate(root); migrated.failed()) {
        return migrated;
    }
    if (auto restored = AudioAsset::restore(root); restored.failed()) {
        return restored;
    }
    project = root;
    return Result::ok();
}

}
