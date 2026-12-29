#pragma once

#include <JuceHeader.h>

#include <functional>
#include <vector>

namespace CycleV2 {

class SidebarTagCloud final : public juce::Component {
public:
    using ChangeCallback = std::function<void()>;

    static void styleHeading(juce::Label& heading);
    void setTags(juce::StringArray tags);
    void setRecordTags(juce::StringArray tags);
    void setEditCallback(std::function<void(const juce::String&)> callback);
    juce::Colour tagAccent(const juce::String& tag) const;
    void setFavoritesAvailable(bool available);
    bool favoritesOnly() const { return favoriteSelected; }
    const juce::StringArray& selectedTags() const { return selected; }
    static bool matchesAll(const juce::StringArray& selected, const juce::StringArray& recordTags);
    bool matches(const juce::StringArray& recordTags) const;
    int preferredHeightForWidth(int width) const;
    void setChangeCallback(ChangeCallback callback);
    std::vector<std::pair<juce::String, juce::Rectangle<float>>>
            pointerTargetsForAutomation() const;

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    struct Chip {
        juce::String tag;
        juce::Rectangle<int> bounds;
        bool favorite {};
    };

    std::vector<Chip> layoutForWidth(int width) const;

    juce::StringArray available;
    juce::StringArray selected;
    juce::StringArray recordTags;
    std::function<void(const juce::String&)> onEdit;
    bool showFavorites {};
    bool favoriteSelected {};
    std::vector<Chip> chips;
    ChangeCallback onChange;
    int hovered { -1 };
};

}
