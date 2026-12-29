#pragma once

#include <JuceHeader.h>

#include <map>

#include "UI/PresetLibraryIndex.h"

namespace CycleV2 {

class PresetBrowserSidebar final : public juce::Component {
public:
    void setRecords(const std::vector<PresetLibraryRecord>& records);
    void setSelection(const PresetLibraryRecord* record);
    bool matches(const PresetLibraryRecord& record) const;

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

    bool matchesPack(const juce::String& pack) const;
    void rebuildRows();
    void paintTag(juce::Graphics& graphics, const Row& row, juce::Rectangle<float> marker,
            juce::Rectangle<float> edit, bool hovered, juce::Colour accent) const;
    void appendPacks(const Pack& parent, const juce::String& path, int depth);
    void paintRow(juce::Graphics& graphics, const Row& row, juce::Rectangle<int> bounds, bool hovered);

    Pack root;
    juce::String selectedPack;
    juce::StringArray collapsed;
    juce::StringArray filters;
    juce::StringArray assigned;
    std::map<juce::String, int, IgnoreCase> counts;
    std::vector<Row> rows;
    juce::Point<int> hover { -1, -1 };
    bool showMore {};
    bool editable {};
};

}
