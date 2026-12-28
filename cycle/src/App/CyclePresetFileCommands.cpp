#include <utility>

#include <App/AppConstants.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "CyclePresetFileCommands.h"
#include "Directories.h"

CyclePresetFileCommands::CyclePresetFileCommands(SingletonRepo& repo, Document& document) :
        SingletonAccessor (&repo, "CyclePresetFileCommands")
    ,   document          (document) {
}

const juce::String& CyclePresetFileCommands::currentPath() const {
    return document.currentFile().getFullPathName();
}

CyclePresetFileCommands::Context CyclePresetFileCommands::capture() const {
    return document.captureFileContext();
}

bool CyclePresetFileCommands::isCurrent(const Context& context) const {
    return document.isCurrentFileContext(context);
}

juce::File CyclePresetFileCommands::findFactoryPresetFile(const juce::String& presetName) const {
    const auto extension = repo->get<AppConstants>("AppConstants").getStringAppConstant(Constants::DocumentExt);
    const auto directories = repo->get<Directories>("Directories").getPresetSearchDirs();
    const auto filename = presetName + "." + extension;
    for (const auto& directory : directories) {
        const juce::File file(directory + filename);
        if (file.existsAsFile()) {
            return file;
        }
    }
    // Preserve every exact-directory override before correcting the reserved
    // factory name used by New on case-sensitive filesystems.
    if (presetName == "Empty") {
        for (const auto& directory : directories) {
            const juce::File file(directory + "empty." + extension);
            if (file.existsAsFile()) {
                return file;
            }
        }
    }
    return {};
}

juce::File CyclePresetFileCommands::factoryEmptyFile() const {
    return findFactoryPresetFile("Empty");
}

bool CyclePresetFileCommands::canSaveOverCurrent() const {
    const auto extension = repo->get<AppConstants>("AppConstants").getStringAppConstant(Constants::DocumentExt);
    return currentPath().isNotEmpty() && !currentPath().endsWithIgnoreCase("empty." + extension);
}

CyclePresetFileCommands::SaveAsDefaults CyclePresetFileCommands::saveAsDefaults() const {
    DocumentDetails proposed(document.getDetails());
    const auto alias = repo->get<Settings>("Settings").getProperty("AuthorAlias", "Anonymous");
    const auto original = proposed.getAuthor();
    if (alias != "Daven") {
        if (original.isEmpty() || original.equalsIgnoreCase("Anonymous")) {
            proposed.setAuthor(alias);
        } else if (!original.containsIgnoreCase(alias)) {
            proposed.setAuthor(original + ", " + alias);
        }
        if (proposed.getPack().equalsIgnoreCase("Factory")) {
            proposed.setPack("none");
        }
    }
    const auto path = repo->get<Directories>("Directories").getUserPresetDir() + proposed.getName();
    return { capture(), juce::File::getCurrentWorkingDirectory().getChildFile(path), proposed };
}

CyclePresetFileCommands::Result CyclePresetFileCommands::saveCurrent(const Context& context) {
    if (!document.isCurrentFileContext(context)) {
        return { Result::Status::Stale, {}, "The current preset changed before saving", false };
    }
    if (!canSaveOverCurrent()) {
        return { Result::Status::NeedsSaveAs, {}, {}, false };
    }
    return write(context, document.currentFile(), document.getDetails(), {}, false);
}

CyclePresetFileCommands::Result CyclePresetFileCommands::saveAs(const SaveAsDefaults& defaults, const Request& request) {
    if (!document.isCurrentFileContext(defaults.context)) {
        return { Result::Status::Stale, {}, "The current preset changed before saving", false };
    }
    if (request.selectedFile == juce::File()) {
        return { Result::Status::Failed, {}, "No preset file was selected", false };
    }
    const auto extension = repo->get<AppConstants>("AppConstants").getStringAppConstant(Constants::DocumentExt);
    auto filename = request.selectedFile.getFullPathName();
    if (!filename.endsWith(extension)) {
        filename += "." + extension;
    }
    DocumentDetails proposed(defaults.details);
    proposed.setRevision(0);
    proposed.setName(request.selectedFile.getFileNameWithoutExtension());
    proposed.setAuthor(request.author.isEmpty() ? "Anonymous" : request.author);
    proposed.setPack(request.pack);
    juce::StringArray tags;
    tags.addTokens(request.tags.removeCharacters("\t. ").toLowerCase(), ",", {});
    tags.trim();
    proposed.setTags(tags);
    proposed.setDateMillis(juce::Time::currentTimeMillis());
    return write(defaults.context, juce::File(filename), proposed, request.overwriteApproved, true);
}

CyclePresetFileCommands::Result CyclePresetFileCommands::write(Context context, juce::File file,
        const DocumentDetails& proposedDetails, const juce::File& overwriteApproved, bool saveAs) {
    const bool existed = file.existsAsFile();
    if (saveAs && existed && overwriteApproved != file) {
        return { Result::Status::NeedsOverwrite, file, {}, false };
    }
    auto staged = document.stageSave(file, proposedDetails);
    if (!document.isCurrentFileContext(context)) {
        return { Result::Status::Stale, file, "The current preset changed before saving", false };
    }
    if (staged.result.status != Document::SaveResult::Status::Prepared) {
        return { Result::Status::Failed, file, staged.result.error, false };
    }
    if (saveAs && !existed && file.existsAsFile() && overwriteApproved != file) {
        return { Result::Status::NeedsOverwrite, file, {}, false };
    }
    const auto saved = document.commitSave(std::move(staged));
    const auto receipt = saved ? std::optional<SavedReceipt> { SavedReceipt { context, capture() } }
                               : std::nullopt;
    if (saved.status == Document::SaveResult::Status::Stale) {
        return { Result::Status::Stale, file, saved.error, false };
    }
    return saved ? Result { Result::Status::Saved, file, {}, !existed, receipt }
                 : Result { Result::Status::Failed, file, saved.error, false };
}
