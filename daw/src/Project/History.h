#pragma once

#include "Project/RevisionStore.h"

namespace Daw {

class EditJournal;

class ProjectHistory {
public:
    ProjectHistory(const juce::File& library, const juce::String& projectId);

    static juce::var list(const juce::File& library);
    juce::Result refresh();
    juce::Result exportTo(const juce::File& destination, Tree project, const juce::String& selection,
            const EditJournal& journal) const;
    juce::Result publish(const juce::var& active, const juce::String& projectName);
    juce::var inspect(const juce::String& active) const;
    juce::var head(const juce::String& variation) const;
    juce::var findRevision(const juce::String& id) const;
    juce::String nextName() const;

    juce::Result checkpoint(Tree project, const juce::String& selection, const juce::String& variation,
            const juce::String& name, juce::var& revision);

    juce::Result branchFromEdit(Tree project, const juce::String& variation, const juce::var& checkpoint,
            const juce::String& editId, juce::var& revision);

    static constexpr int automaticLimit = 12;
    static constexpr juce::int64 automaticBudget = 512LL * 1024 * 1024;
    juce::Result writeRecovery(const RevisionStore::Capture&, const juce::StringArray& unavailable,
            juce::int64 budget = automaticBudget);
    juce::Result score(const juce::String& revisionId, juce::var& document) const;
    juce::Result recall(const juce::var& revision, Tree& project) const;
    juce::var advance(const juce::String& variation, const juce::var& revision);

private:
    juce::var append(const juce::String& variation, const juce::String& snapshot,
            const juce::String& name, const juce::String& source);

    void trimAutomatic(juce::int64 budget);
    void pruneRecoveryObjects() const;
    const RevisionStore& storage(const juce::var& revision) const;

    juce::String lineage;
    juce::File index;
    RevisionStore store;
    RevisionStore recovery;
    juce::String generation;
    juce::String activeId;
    juce::Array<juce::var> records;
    std::map<juce::String, juce::var> heads;
};

}
