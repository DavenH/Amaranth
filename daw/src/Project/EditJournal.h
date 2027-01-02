#pragma once

#include <deque>
#include <optional>

#include "Project/NoteComparison.h"

namespace Daw {

class EditJournal {
    friend class JournalFile;
    struct Change {
        enum class Kind { Set, Erase, Insert, Remove, Move };

        Kind kind;
        std::vector<int> path;
        juce::Identifier key;
        juce::var value;
        int index = 0;
        int destination = 0;

        juce::var target(const juce::var& score) const;
        bool apply(juce::var& score) const;
    };

    struct Review {
        bool changed = false;
        juce::String element, property, subject, kind;
        NoteComparison::Summary notes;
        juce::var original, edited;

        void record(const juce::var& node, const juce::Identifier& key, const juce::var& next);
        void compare(const juce::var& before, const juce::var& after);
    };

    struct Entry {
        juce::String id, operation, created;
        std::vector<Change> changes;
        size_t bytes = 0;
        juce::var frame;
        juce::String abandoned, resumedFrom;

        juce::String label;
        juce::var plugin;
        mutable std::optional<Review> review;
        Review advanceReview(juce::var& score) const;
    };

public:
    static constexpr size_t interval = 32;
    static constexpr size_t activeDays = 30;
    static constexpr size_t budget = 32 * 1024 * 1024;

    class Transaction final : private Tree::Listener {
    public:
        explicit Transaction(Tree root);
        ~Transaction() override;
        void commit(EditJournal&, const juce::String& operation, juce::Time now = juce::Time::getCurrentTime(),
                const juce::String& label = {}, juce::var plugin = {});

    private:
        void valueTreePropertyChanged(Tree&, const juce::Identifier&) override;
        void valueTreeChildAdded(Tree&, Tree&) override;
        void valueTreeChildRemoved(Tree&, Tree&, int) override;
        void valueTreeChildOrderChanged(Tree&, int, int) override;
        std::vector<int> path(Tree node) const;

        Tree project;
        std::vector<Change> changes;
        juce::var lastArray, frozenArray;

        JUCE_DECLARE_NON_COPYABLE(Transaction)
    };

    struct Step {
        juce::String before, after, operation, label;
        std::vector<int> owner;
        juce::var plugin;
        std::vector<Tree> detachedSlots;
    };
    struct Cursor {
        std::vector<Step> undo, redo;
    };
    Cursor cursor() const;
    bool restoreSetting(Tree slot) const;
    void travel(Tree project, bool undo, const juce::String& label);
    static juce::String describeOperation(const juce::String& operation);

    explicit EditJournal(Tree project, size_t byteBudget = budget);
    void reset(Tree project);
    const juce::String& tip() const { return entries.empty() ? baseId : entries.back().id; }
    juce::var inspect(bool review = false) const;
    juce::var score(const juce::String& id) const;

private:
    struct Position {
        int undo = -1;
        int redo = -1;
        int target = -1;
    };
    std::vector<Position> positions() const;
    static juce::var copyNodes(const juce::var&);
    static size_t cost(const Entry&);
    juce::var reconstruct(size_t index) const;
    void append(Entry entry);
    void compactDays();
    void trim();
    void resume(Tree project);
    size_t sinceFrame = 0;
    size_t deltaBytes = 0;
    size_t undoDepth = 0;
    juce::String undoneTip;
    mutable juce::String cachedId;
    mutable juce::var cached;
    juce::var base;
    juce::String baseId;
    std::deque<Entry> entries;
    size_t byteLimit;
    size_t bytes = 0;
};

}
