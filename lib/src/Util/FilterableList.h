#pragma once

#include "FilteredCollection.h"

template<class T>
class FilterableList : public FilteredCollection<T> {
public:
    virtual ~FilterableList() = default;

    virtual void doChangeUpdate() = 0;
    virtual void triggerLoadItem() = 0;

    void resetList() {
        filterList(juce::StringArray());
    }

    void filterList(const juce::StringArray& searchStrings) {
        this->filterItems(searchStrings, [this](T& item, const juce::String& text) {
            return containsString(item, text);
        });

        listBox->updateContent();

        if (!this->filteredItems.isEmpty()) {
            listBox->selectRow(0);
        }

        doChangeUpdate();
    }

protected:
    using FilteredCollection<T>::allItems;
    using FilteredCollection<T>::filteredItems;
    using FilteredCollection<T>::sortForwards;

    void setListBox(juce::ListBox* listbox) {
        listBox = listbox;
    }

    virtual bool containsString(T& item, const juce::String& str) = 0;

    juce::ListBox* listBox = nullptr;
};
