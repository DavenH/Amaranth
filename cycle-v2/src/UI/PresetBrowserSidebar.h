#pragma once

#include <JuceHeader.h>

#include <map>

#include "UI/PresetLibraryIndex.h"

namespace CycleV2 {

class PresetBrowserSidebar final :
        public juce::Component,
        public juce::DragAndDropTarget {
public:
    void setFolders(const juce::StringArray& folders);
    void setRecords(const std::vector<PresetLibraryRecord>& records, const juce::StringArray& paths);
    const juce::String& currentPack() const { return selectedPack; }
    void remapPack(const juce::String& from, const juce::String& to);
    bool isInterestedInDragSource(const SourceDetails& source) override;
    void itemDragMove(const SourceDetails& source) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails& source) override;
    void setSelection(const PresetLibraryRecord* record);
    bool matches(const PresetLibraryRecord& record) const;

    std::function<void(const juce::String&, juce::Rectangle<int>)> onManage;
    std::function<void(const juce::File&, const juce::String&)> onDrop;
    std::function<void()> onFilter;
    std::function<void(const juce::String&)> onEdit;

    void paint(juce::Graphics& graphics) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    struct IgnoreCase {
        bool operator()(const juce::String& a, const juce::String& b) const { return a.compareIgnoreCase(b) < 0; }
    };

    struct Pack {
        int count {};
        std::map<juce::String, Pack> children;
    };

    enum class Kind { Heading, Pack, Tag, More };

    struct Row {
        Kind kind;
        juce::String name;
        int count {};
        int indent {};
        bool branch {};
    };

    juce::String packAt(juce::Point<int> point) const;
    void rebuildRows();
    void paintTag(juce::Graphics& graphics, const Row& row, juce::Rectangle<float> marker,
            juce::Rectangle<float> edit, bool hovered, juce::Colour accent) const;
    void addPath(const juce::String& path, int count);
    void appendPacks(const Pack& parent, const juce::String& path, int depth);
    void paintRow(juce::Graphics& graphics, const Row& row, juce::Rectangle<int> bounds, bool hovered);

    Pack root;
    juce::String selectedPack;
    juce::String dropTarget;
    juce::StringArray collapsed;
    juce::StringArray filters;
    juce::StringArray assigned;
    std::map<juce::String, int, IgnoreCase> counts;
    std::vector<Row> rows;
    juce::Point<int> hover { -1, -1 };
    bool showMore {};
    bool editable {};
    bool foldersOnly {};
};

}
