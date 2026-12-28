#pragma once

#include <functional>
#include <set>
#include <unordered_map>

#include "DocumentDetails.h"
#include "../../Util/FilteredCollection.h"

struct PresetCatalogPreferences {
    bool apply(DocumentDetails& details) const;

    std::set<int> dismissed;
    std::unordered_map<int, float> ratings;
};

struct PresetCatalogScan {
    juce::Array<DocumentDetails, juce::CriticalSection> rows;
    bool cancelled = false;
};

class PresetCatalog : private FilteredCollection<DocumentDetails> {
public:
    using Rows = FilteredCollection<DocumentDetails>::Items;
    using Cancelled = std::function<bool()>;

    // Roots are the caller's ordered search directories, not recursively discovered paths.
    static PresetCatalogScan scan(const juce::StringArray& roots, const juce::String& extension,
                                  int magicValue, const Cancelled& cancelled = {});
    static bool containsString(const DocumentDetails& details, const juce::String& text);
    static bool activatesColumn(int columnId);

    // A worker owns its scan; only the control thread mutates a published catalog.
    // Cancelled scans leave the current rows, search, sort and selection untouched.
    bool replace(PresetCatalogScan scan, const PresetCatalogPreferences& preferences = {});
    void setSearch(const juce::String& text);
    void setSort(DocumentDetails::DocumentColumn column, bool sortForwards);
    bool select(const juce::String& path);
    bool select(int row);
    const DocumentDetails* adjacent(int delta);

    // Row pointers remain valid only until the next catalog mutation. IDs are filenames,
    // always overwritten with the actual full path during scanning, never preference hashes.
    const DocumentDetails* selected() const { return selectedItem(); }
    int selectedRow() const { return getSelectedIndex(); }
    const Rows& rows() const { return filteredItems; }

private:
    void refilter();

    DocumentDetails::DocumentColumn sortColumn = DocumentDetails::Name;
    juce::StringArray searchStrings;
};
