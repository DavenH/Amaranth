#include "PresetCatalog.h"

#include "PresetFileReader.h"

namespace {
    bool readCatalogRow(const juce::File& file, DocumentDetails& details, int magicValue,
                        const PresetCatalog::Cancelled& cancelled) {
        details.setName(file.getFileNameWithoutExtension());
        details.setRevision(-1);
        details.setDateMillis(file.getCreationTime().toMilliseconds());

        if (!PresetFileReader::readDetails(file, details, magicValue, cancelled)) {
            return false;
        }

        details.setFilename(file.getFullPathName());
        details.setSizeBytes(static_cast<int>(file.getSize()));
        return true;
    }

    void scanDirectory(PresetCatalogScan& result, const juce::String& root,
                       const juce::String& extension, int magicValue,
                       const PresetCatalog::Cancelled& cancelled) {
        if (root.isEmpty()) {
            return;
        }

        const juce::File directory(root);

        if (!directory.exists() || !directory.isDirectory()) {
            return;
        }

        juce::Array<juce::File> files;
        directory.findChildFiles(files, juce::File::findFiles, false, "*." + extension,
                                 juce::File::FollowSymlinks::no);

        for (const auto& file : files) {
            if (cancelled()) {
                return;
            }

            DocumentDetails details;

            if (readCatalogRow(file, details, magicValue, cancelled)) {
                result.rows.add(details);
            }
        }
    }
}

bool PresetCatalogPreferences::apply(DocumentDetails& details) const {
    const int code = details.getKey().hashCode();

    if (dismissed.find(code) != dismissed.end()) {
        return false;
    }

    const auto rating = ratings.find(code);

    if (rating != ratings.end()) {
        details.setRating(rating->second);
    }

    return true;
}

PresetCatalogScan PresetCatalog::scan(
        const juce::StringArray& roots, const juce::String& extension,
        int magicValue, const Cancelled& cancelled) {
    PresetCatalogScan result;

    if (extension.isEmpty()) {
        return result;
    }

    const Cancelled isCancelled = [&result, &cancelled] {
        result.cancelled = result.cancelled || (cancelled && cancelled());
        return result.cancelled;
    };

    for (const auto& root : roots) {
        if (isCancelled()) {
            break;
        }

        scanDirectory(result, root, extension, magicValue, isCancelled);
    }

    if (isCancelled()) {
        result.rows.clear();
    }

    return result;
}

bool PresetCatalog::containsString(const DocumentDetails& details, const juce::String& text) {
    if (details.getName().containsIgnoreCase(text)) {
        return true;
    }

    if (details.getAuthor().containsIgnoreCase(text)) {
        return true;
    }

    if (details.getPack().containsIgnoreCase(text)) {
        return true;
    }

    for (const auto& tag : details.getTags()) {
        if (tag.containsIgnoreCase(text)) {
            return true;
        }
    }

    return false;
}

bool PresetCatalog::activatesColumn(int columnId) {
    return columnId != DocumentDetails::Modified;
}

bool PresetCatalog::replace(PresetCatalogScan scan, const PresetCatalogPreferences& preferences) {
    if (scan.cancelled) {
        return false;
    }

    allItems.clear();

    for (auto& details : scan.rows) {
        if (preferences.apply(details)) {
            allItems.add(details);
        }
    }

    refilter();
    return true;
}

void PresetCatalog::setSearch(const juce::String& text) {
    searchStrings = searchTokens(text);
    refilter();
}

void PresetCatalog::setSort(DocumentDetails::DocumentColumn column, bool sortForwards) {
    sortColumn = column;
    setSortDirection(sortForwards);
    refilter();
}

bool PresetCatalog::select(const juce::String& path) {
    for (int row = 0; row < filteredItems.size(); ++row) {
        if (filteredItems.getReference(row).getFilename() == path) {
            return select(row);
        }
    }

    return select(-1);
}

bool PresetCatalog::select(int row) {
    return selectItem(row);
}

const DocumentDetails* PresetCatalog::adjacent(int delta) {
    adjacentItem(delta);
    return selected();
}

void PresetCatalog::refilter() {
    filterItems(searchStrings, containsString, [this](const DocumentDetails& first,
                                                     const DocumentDetails& second) {
        return first.lessThan(second, sortColumn);
    });
}
