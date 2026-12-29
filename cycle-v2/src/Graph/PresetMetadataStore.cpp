#include "Graph/PresetMetadataStore.h"

#include "Graph/PresetPresentation.h"

namespace CycleV2 {

namespace {

template <typename Edit>
bool saveMetadata(const juce::File& file, juce::String& error, Edit edit) {
    juce::var root;
    if (juce::JSON::parse(file.loadFileAsString(), root).failed()) {
        error = "The preset file is not valid JSON.";
        return false;
    }
    auto* object = root.getDynamicObject();
    auto presentation = object == nullptr
            ? juce::var() : object->getProperty("presetPresentation");
    auto* metadata = presentation.getDynamicObject();
    if (metadata == nullptr) {
        error = "The preset has no editable metadata.";
        return false;
    }
    if (!edit(*metadata, presentation, error)) {
        return false;
    }

    juce::TemporaryFile temporary(file);
    if (!temporary.getFile().replaceWithText(juce::JSON::toString(root, true))
            || !temporary.overwriteTargetFileWithTemporary()) {
        error = "The preset file could not be saved.";
        return false;
    }
    error.clear();
    return true;
}

}

juce::StringArray PresetMetadataStore::normalize(juce::StringArray tags) {
    tags.trim();
    tags.removeEmptyStrings();
    tags.removeDuplicates(true);
    return tags;
}

bool PresetMetadataStore::save(
        const juce::File& file,
        juce::StringArray tags,
        juce::String& error) {
    tags = normalize(std::move(tags));
    return saveMetadata(file, error,
            [&tags](juce::DynamicObject& metadata,
                    const juce::var& presentation,
                    juce::String& saveError) {
                juce::Array<juce::var> encodedTags;
                for (const auto& tag : tags) {
                    encodedTags.add(tag);
                }
                metadata.setProperty("tags", std::move(encodedTags));
                if (PresetPresentationCodec::readMetadataJSON(presentation)
                        .presentation.tags != tags) {
                    saveError = "The tags could not be encoded.";
                    return false;
                }
                return true;
            });
}

bool PresetMetadataStore::saveTitle(
        const juce::File& file,
        const juce::String& title,
        juce::String& error) {
    const auto normalized = title.trim();
    if (normalized.isEmpty()) {
        error = "Enter a title.";
        return false;
    }
    return saveMetadata(file, error,
            [&normalized](juce::DynamicObject& metadata,
                    const juce::var& presentation,
                    juce::String& saveError) {
                metadata.setProperty("title", normalized);
                if (PresetPresentationCodec::readMetadataJSON(presentation)
                        .presentation.title != normalized) {
                    saveError = "The title could not be encoded.";
                    return false;
                }
                return true;
            });
}

juce::Result PresetMetadataStore::PackBatch::prepare(const std::vector<PresetPackChange>& changes) {
    using namespace juce;
    files.clear();
    std::vector<Replacement> prepared;
    for (const auto& change : changes) {
        const auto& file = change.file;
        const auto modified = file.getLastModificationTime().toMilliseconds();
        const auto original = file.loadFileAsString();
        auto root = JSON::parse(original);
        auto* object = root.getDynamicObject();
        if (object == nullptr || !file.hasWriteAccess()) {
            return Result::fail("Cannot edit " + file.getFileName());
        }
        if (!object->hasProperty("presetPresentation")) {
            object->setProperty("presetPresentation", PresetPresentationCodec::writeJSON({}));
        }
        auto* metadata = object->getProperty("presetPresentation").getDynamicObject();
        if (metadata == nullptr || metadata->getProperty("pack").toString() != change.before) {
            return Result::fail("Pack changed or unavailable in " + file.getFileName());
        }
        if (change.after.isEmpty()) {
            metadata->removeProperty("pack");
        } else {
            metadata->setProperty("pack", change.after);
        }
        if (PresetPresentationCodec::readMetadataJSON(object->getProperty("presetPresentation"))
                .presentation.pack != change.after) {
            return Result::fail("Unsupported preset metadata in " + file.getFileName());
        }
        auto staged = std::make_unique<TemporaryFile>(file);
        if (!staged->getFile().replaceWithText(JSON::toString(root, true))) {
            return Result::fail("Cannot stage " + file.getFileName());
        }
        prepared.push_back({ std::move(staged), original, modified });
    }
    files = std::move(prepared);
    return Result::ok();
}

juce::Result PresetMetadataStore::PackBatch::commit() {
    using namespace juce;
    for (const auto& entry : files) {
        const auto& file = entry.staged->getTargetFile();
        if (!file.existsAsFile() || file.getLastModificationTime().toMilliseconds() != entry.modified) {
            return Result::fail(file.getFileName() + " changed during the edit.");
        }
    }
    for (size_t i = 0; i < files.size(); ++i) {
        if (files[i].staged->overwriteTargetFileWithTemporary()) {
            continue;
        }
        String error = "Cannot replace " + files[i].staged->getTargetFile().getFileName();
        for (size_t j = 0; j < i; ++j) {
            const auto& file = files[j].staged->getTargetFile();
            if (!file.replaceWithText(files[j].original)) {
                error += "\nCould not restore " + file.getFullPathName();
            }
        }
        return Result::fail(error);
    }
    return Result::ok();
}

}
