#pragma once

#include "JuceHeader.h"

template<class T>
class FilteredCollection {
public:
    using Items = juce::Array<T, juce::CriticalSection>;

    static juce::StringArray searchTokens(const juce::String& text) {
        juce::StringArray result;
        if (text.contains(" ")) {
            result.addTokens(text, " ", juce::String());
        } else {
            result.add(text);
        }
        return result;
    }

    template<class Contains, class Less>
    void filterItems(const juce::StringArray& searchStrings, Contains contains, Less less) {
        filteredItems.clear();

        if (searchStrings.isEmpty() || searchStrings[0].isEmpty()) {
            filteredItems.addArray(allItems);
        } else {
            for (auto& item : allItems) {
                bool containsAll = true;

                for (const auto& searchString : searchStrings) {
                    containsAll &= contains(item, searchString);
                }

                if (containsAll) {
                    filteredItems.add(item);
                }
            }
        }

        sortItems(less);
        selectItem(0);
    }

    template<class Contains>
    void filterItems(const juce::StringArray& searchStrings, Contains contains) {
        filterItems(searchStrings, contains, [](const T& first, const T& second) {
            return first < second;
        });
    }

    bool selectItem(int row) {
        selectedItemIndex = juce::isPositiveAndBelow(row, filteredItems.size()) ? row : -1;
        return selectedItemIndex >= 0;
    }

    int adjacentItem(int delta) {
        const int count = filteredItems.size();

        if (count == 0) {
            selectItem(-1);
            return -1;
        }

        const auto offset = (juce::int64(selectedItemIndex) + delta) % count;
        selectItem(static_cast<int>((count + offset) % count));
        return selectedItemIndex;
    }

    const T* selectedItem() const {
        return juce::isPositiveAndBelow(selectedItemIndex, filteredItems.size())
                ? &filteredItems.getReference(selectedItemIndex) : nullptr;
    }

    int getSelectedIndex() const { return selectedItemIndex; }
    void setSortDirection(bool isForwards) { sortForwards = isForwards; }
    const Items& getFilteredItems() const { return filteredItems; }
    Items& getFilteredItemsMutable() { return filteredItems; }

protected:
    bool sortForwards = false;
    Items allItems;
    Items filteredItems;

private:
    template<class Less>
    void sortItems(Less& less) {
        struct Comparator {
            int compareElements(const T& first, const T& second) const {
                const int direction = reverse ? 1 : -1;
                return less(first, second) ? direction : (less(second, first) ? -direction : 0);
            }

            bool reverse;
            Less& less;
        } comparator { sortForwards, less };

        // The legacy browser's "forwards" flag intentionally selects reverse order.
        filteredItems.sort(comparator);
    }

    int selectedItemIndex = -1;
};
