#pragma once

#include "Project/EditJournal.h"

namespace Daw {

// One writer per open variation. Only frozen score values cross the worker boundary.
class JournalFile : public std::enable_shared_from_this<JournalFile> {
public:
    JournalFile(const juce::File& library, Tree project, EditJournal& journal);

    void save(const EditJournal&, juce::ThreadPool* writer);
    juce::String error() const;
    static juce::Result exportTo(const juce::File& library, const juce::File& destination,
            const juce::String& variation, const EditJournal& current);
    static juce::File path(const juce::File& library, const juce::String& projectId, const juce::String& variation);

private:
    using Change = EditJournal::Change;
    static juce::var encode(const EditJournal&);
    static bool decode(const juce::var&, EditJournal&);
    static bool decodeChange(const juce::var&, Change&);
    void write(const juce::var&, const juce::String& tip, juce::uint64 ticket);

    juce::File file;
    juce::String generation, savedId;
    bool damaged = false;
    mutable juce::CriticalSection lock;
    juce::String failure;
    juce::uint64 sequence = 0;
};

}
