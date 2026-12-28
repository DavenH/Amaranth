#pragma once

#include <optional>

#include <App/Doc/Document.h>
#include <App/SingletonAccessor.h>

class SingletonRepo;

// Original preset Save/SaveAs policy over Document's one checked file writer.
// Toolkit callers settle live edits first and clear their history only on Saved.
class CyclePresetFileCommands final : public SingletonAccessor {
public:
    using Context = Document::FileContext;

    struct SaveAsDefaults {
        Context context;
        juce::File initialFile;
        DocumentDetails details;
    };

    struct Request {
        juce::File selectedFile;
        juce::String author;
        juce::String pack;
        juce::String tags;
        // File dialogs may approve their selected path before an extension is
        // appended. Approval belongs to that exact final file, not a free bool.
        juce::File overwriteApproved;
    };

    struct SavedReceipt {
        Context source;
        Context saved;
    };

    struct Result {
        enum class Status { Saved, NeedsSaveAs, NeedsOverwrite, Stale, Failed };
        Status status { Status::Failed };
        juce::File file;
        juce::String error;
        bool newFile {};
        std::optional<SavedReceipt> receipt {};
        explicit operator bool() const { return status == Status::Saved; }
    };

    CyclePresetFileCommands(SingletonRepo& repo, Document& document);

    const juce::String& currentPath() const;
    Context capture() const;
    bool isCurrent(const Context& context) const;
    juce::File findFactoryPresetFile(const juce::String& presetName) const;
    juce::File factoryEmptyFile() const;
    bool canSaveOverCurrent() const;
    SaveAsDefaults saveAsDefaults() const;
    Result saveCurrent(const Context& context);
    Result saveAs(const SaveAsDefaults& defaults, const Request& request);

private:
    Result write(Context context, juce::File file,
                 const DocumentDetails& proposedDetails, const juce::File& overwriteApproved, bool saveAs);

    Document& document;
};
