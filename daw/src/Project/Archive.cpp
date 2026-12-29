#include "Project/AudioAsset.h"
#include "Project/Project.h"

namespace Daw {

using namespace juce;

using StateBlocks = std::map<String, MemoryBlock>;
using StateReferences = std::map<String, String>;

static bool isPlugin(const Identifier& type) {
    return type == Identifier("instrument") || type == Identifier("effect");
}

static var describeNode(Tree node, StateBlocks* states, const ProjectSnapshot::Recordings* recordings) {
    var result = object({ { "kind", node.getType().toString() } });
    auto* out = result.getDynamicObject();
    for (int i = 0; i < node.getNumProperties(); ++i) {
        const auto key = node.getPropertyName(i);
        if (key != Identifier("state") && key != Identifier("decodedAudio")) {
            out->setProperty(key, node[key]);
        }
    }
    if (recordings && node.hasProperty("audioPath")) {
        if (auto it = recordings->find(node["audioPath"].toString()); it != recordings->end()) {
            out->setProperty("audioPath", it->second);
        }
    }
    if (states != nullptr && isPlugin(node.getType()) && node["state"].isBinaryData()) {
        const auto& block = *node["state"].getBinaryData();
        states->emplace(node["id"].toString(), block);
        out->setProperty("state", object({ { "sha256", SHA256(block).toHexString() } }));
    }
    Array<var> entries;
    for (auto child : node) {
        entries.add(describeNode(child, states, recordings));
    }
    if (!entries.isEmpty()) {
        out->setProperty("children", entries);
    }
    return result;
}

var describe(Tree node) {
    return describeNode(node, nullptr, nullptr);
}

static String entryName(const String& id) {
    return "states/" + String::toHexString(id.toRawUTF8(), id.getNumBytesAsUTF8(), 0) + ".bin";
}

ProjectSnapshot::ProjectSnapshot(Tree project, const String& selection, const Recordings* managed) {
    auto document = describeNode(project, &states, managed);
    if (managed) {
        // Variation membership belongs to the revision, not the shared musical state.
        document.getDynamicObject()->removeProperty("variation");
    }
    if (selection.isNotEmpty()) {
        document.getDynamicObject()->setProperty("selectedClip", selection);
    }
    manifest = JSON::toString(document);
}

Result saveProject(Tree project, const File& file, const String& selection) {
    return ProjectSnapshot(project, selection).write(file);
}

Result ProjectSnapshot::write(const File& file) const {
    if (manifest.getNumBytesAsUTF8() > manifestLimit) {
        return Result::fail("Project manifest exceeds size limit");
    }
    TemporaryFile temp(file);
    ZipFile::Builder archive;
    const auto now = Time::getCurrentTime();
    archive.addEntry(new MemoryInputStream(manifest.toRawUTF8(), manifest.getNumBytesAsUTF8(), false),
            5, "manifest.json", now);
    for (const auto& [id, block] : states) {
        if (block.getSize() > stateLimit) {
            return Result::fail("Plugin state exceeds size limit");
        }
        archive.addEntry(new MemoryInputStream(block, false), 5, entryName(id), now);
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

static Tree decode(const var& item, int depth, StateReferences& references) {
    const auto kind = item["kind"].toString();
    if (!item.isObject() || kind.isEmpty() || depth > 2) {
        return {};
    }
    if (item.hasProperty("state")) {
        const auto digest = item["state"]["sha256"];
        if (depth != 2 || !isPlugin(kind)
                || !digest.isString() || digest.toString().length() != 64) {
            return {};
        }
        references.emplace(item["id"].toString(), digest.toString());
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
            auto node = decode(child, depth + 1, references);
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

// Link equality is checked before migration. Share one identified array per pattern.
static void identifyPatterns(Tree track) {
    std::map<String, Tree> patterns;
    for (auto clip : track) {
        if (!clip.hasType("clip")) {
            continue;
        }
        Tree owner = clip;
        if (clip.hasProperty("patternId")) {
            owner = patterns.emplace(clip["patternId"].toString(), clip).first->second;
        }
        for (auto key : { "notes", "cc" }) {
            if (clip.hasProperty(key)) {
                clip.setProperty(key, owner == clip ? identifyEvents(clip[key]) : owner[key], nullptr);
            }
        }
    }
}

static Result restoreState(ZipFile& archive, Tree slot, const String& expected) {
    const String id = slot["id"];
    auto* entry = archive.getEntry(entryName(id));
    if (!entry) {
        return expected.isEmpty() ? Result::ok() : Result::fail("Missing plugin state for " + id);
    }
    std::unique_ptr<InputStream> stream(archive.createStreamForEntry(*entry));
    MemoryBlock state;
    if (!stream || entry->uncompressedSize > ProjectSnapshot::stateLimit
            || (int64) stream->readIntoMemoryBlock(state, ProjectSnapshot::stateLimit + 1) != entry->uncompressedSize
            || (expected.isNotEmpty() && SHA256(state).toHexString() != expected)) {
        return Result::fail("Invalid plugin state for " + id);
    }
    slot.setProperty("state", var(std::move(state)), nullptr);
    return Result::ok();
}

Result readProject(const File& file, Tree& project) {
    ZipFile archive(file);
    auto* manifest = archive.getEntry("manifest.json");
    if (!manifest || manifest->uncompressedSize > ProjectSnapshot::manifestLimit) {
        return Result::fail("Invalid manifest");
    }
    std::unique_ptr<InputStream> input(archive.createStreamForEntry(*manifest));
    if (!input) {
        return Result::fail("Unreadable manifest");
    }
    return ProjectSnapshot::restore(JSON::parse(*input), project, [&](Tree slot, const String& expected) {
        return restoreState(archive, slot, expected);
    });
}

Result ProjectSnapshot::restore(const var& document, Tree& project, const LoadState& loadState) {
    StateReferences references;
    auto root = decode(document, 0, references);
    auto status = validate(root);
    if (status.failed()) {
        return status;
    }
    if (!root.hasProperty("projectId")) {
        root.setProperty("projectId", Uuid().toString(), nullptr);
    }
    for (auto track : root) {
        if (auto restored = restoreLinks(track); restored.failed()) {
            return restored;
        }
        identifyPatterns(track);
        const int originalCount = track.getNumChildren();
        for (int i = 0; i < originalCount; ++i) {
            auto clip = track.getChild(i);
            if (clip.hasType("clip")) {
                separateControllers(clip, nullptr);
            }
        }
        for (auto slot : track) {
            if (!isPlugin(slot.getType())) {
                continue;
            }
            if (auto result = loadState(slot, references[slot["id"].toString()]); result.failed()) {
                return result;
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
