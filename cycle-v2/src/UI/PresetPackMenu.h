#pragma once

#include <JuceHeader.h>

#include "UI/PresetPacks.h"

namespace CycleV2 {

class PresetPackMenu final : public juce::Component {
public:
    explicit PresetPackMenu(PresetPacks& packs);
    void choose(const PresetLibraryRecord& record, juce::Rectangle<int> target);
    void manage(const juce::String& path, const juce::String& selected, juce::Rectangle<int> target);
    void dismiss();
    void paint(juce::Graphics& graphics) override;
    void mouseDown(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;
    std::function<void(const juce::Result&)> onSubmit;

private:
    enum class Form { Create, Rename, Move };

    void begin(const juce::String& heading);
    void addRow(const juce::String& label, std::function<void()> action,
            const juce::String& pack = {}, bool current = false);
    void show(int height);
    void showRows();
    void edit(Form form, const juce::String& parent);
    void submit();

    PresetPacks& packs;
    juce::Rectangle<int> anchor;
    juce::Rectangle<int> panel;
    juce::String source;
    juce::String heading;
    juce::File preset;
    Form form { Form::Create };
    juce::StringArray destinations;
    juce::Viewport viewport;
    juce::Component list;
    juce::OwnedArray<juce::Button> rows;
    juce::TextEditor name;
    juce::ComboBox parentPack;
    juce::TextButton save;
    juce::TextButton cancel { "Cancel" };
    juce::ShapeButton close;
    juce::Label error;
};

}
