#include "Hosting/EditorWindow.h"
#include "Hosting/SampleTransfer.h"

#include "UI/ParameterEditor.h"

namespace Daw {

using namespace juce;

class EditorWindow::Selector final : public Component {
public:
    Selector(EditorWindow& window, bool light, Menu menu) :
            palette(light) {
        for (auto& button : buttons) {
            addAndMakeVisible(button);
            button.setRadioGroupId(1);
            button.onClick = [&window, &button] {
                if (!button.getToggleState()) {
                    window.showEditor(button.getButtonText());
                }
            };
        }
        buttons[0].setEnabled(window.processor.hasEditor());
        if (menu) {
            automate.setName("Automate");
            addAndMakeVisible(automate);
            automate.setTooltip("Create or select an automation clip for this plugin");
            automate.onClick = [this, menu = std::move(menu)] {
                auto items = menu();
                if (!items.getNumItems()) {
                    items.addItem(1, "No automatable parameters", false);
                }
                items.showMenuAsync(PopupMenu::Options().withTargetComponent(&automate)
                        .withTargetScreenArea(automate.getScreenBounds()).withDeletionCheck(automate));
            };
        }
    }

    void select(const String& mode) {
        for (auto& button : buttons) {
            button.setToggleState(button.getButtonText() == mode, dontSendNotification);
        }
    }

    void resized() override {
        const int extra = automate.isVisible() ? jmin(100, getWidth() / 3) : 0;
        const int width = jmin(72, (getWidth() - extra) / 3);
        auto row = getLocalBounds().withSizeKeepingCentre(width * 3 + extra, getHeight());
        automate.setBounds(row.removeFromRight(extra));
        for (auto& button : buttons) {
            button.setBounds(row.removeFromLeft(width));
        }
    }

    void paint(Graphics& g) override {
        g.fillAll(palette.insetBackground);
    }

    Theme palette;

private:
    struct Tab final : TextButton {
        using TextButton::TextButton;

        void paintButton(Graphics& g, bool hover, bool down) override {
            const auto& selector = *static_cast<Selector*>(getParentComponent());
            const auto& theme = selector.palette;
            const bool active = getToggleState();
            const bool action = this == &selector.automate;
            if (active || hover || down || hasKeyboardFocus(false)) {
                g.fillAll(active ? theme.surface : theme.rulerSurface);
            }
            if (action) {
                g.setColour(theme.strongBorder);
                g.fillRect(0, 4, 1, getHeight() - 8);
            }
            const auto ink = action ? theme.copper : active ? theme.text : theme.mutedText;
            g.setColour(ink.withMultipliedAlpha(isEnabled() ? 1.f : 0.55f));
            g.setFont(FontOptions(14.f));
            g.drawText(getButtonText(), getLocalBounds(), Justification::centred);
            if (active) {
                g.setColour(theme.copper);
                g.fillRect(getLocalBounds().removeFromBottom(2));
            }
        }
    };

    Tab automate { String::fromUTF8("Automate ▾") };
    Tab buttons[3] { Tab("Native"), Tab("Strata"), Tab("Generic") };
};

static void loadModes(PropertySet& modes, const File& store) {
    if (store != File()) {
        if (auto xml = parseXML(store)) {
            modes.restoreFromXml(*xml);
        }
    }
}

EditorWindow::EditorWindow(AudioPluginInstance& instance, File preferences, bool light,
        std::function<void()> edited, Menu automation) :
        DocumentWindow(instance.getName(), fold.surface, closeButton)
    ,   processor(instance)
    ,   store(std::move(preferences))
    ,   identity(instance.getPluginDescription().createIdentifierString())
    ,   onEdit(std::move(edited)) {
    setUsingNativeTitleBar(true);
    selector = new Selector(*this, light, std::move(automation));
    setMenuBarComponent(selector);
    const auto type = processor.getPluginDescription();
    const bool apple = type.pluginFormatName == "AudioUnit" && type.fileOrIdentifier.endsWith(",appl");
    PropertySet modes;
    loadModes(modes, store);
    showEditor(modes.getValue(identity, apple ? "Strata" : "Native"));
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

EditorWindow::~EditorWindow() {
    releaseEditor();
}

void EditorWindow::releaseEditor() {
    if (auto* active = processor.getActiveEditor(); active && active == getContentComponent()) {
        processor.editorBeingDeleted(active);
    }
    clearContentComponent();
}

void EditorWindow::showEditor(String mode) {
    const bool remember = getContentComponent() && store != File();
    releaseEditor();
    AudioProcessorEditor* editor = nullptr;
    if (mode == "Strata") {
        editor = new ParameterEditor(processor, selector->palette, onEdit);
    } else if (mode == "Native" && processor.hasEditor()) {
        setSampleEditorTheme(processor, selector->palette.mesa);
        editor = processor.createEditorIfNeeded();
    }
    if (!editor) {
        mode = "Generic";
        editor = new GenericAudioProcessorEditor(processor);
    }
    acceptsSamples = mode == "Native" && supportsSampleImport(processor);
    selector->select(mode);
    setResizable(editor->isResizable(), false);
    setResizeLimits(mode == "Strata" ? 220 : 1, mode == "Strata" ? 108 : 1, 32768, 32768);
    setContentOwned(editor, true);
    if (remember) {
        PropertySet modes;
        loadModes(modes, store);
        modes.setValue(identity, mode);
        store.getParentDirectory().createDirectory();
        modes.createXml("Editors")->writeTo(store);
    }
}

bool EditorWindow::isInterestedInDragSource(const SourceDetails& source) {
    return acceptsSamples && (source.description.hasProperty("sample") || source.description.hasProperty("sampleFolder"));
}

void EditorWindow::itemDropped(const SourceDetails& source) {
    const auto& data = source.description;
    const String path = data.getProperty("sampleFolder", data["sample"]);
    if (isInterestedInDragSource(source) && File::isAbsolutePath(path)) {
        stageSample(processor, File(path), { (int) data["offset"], (int) data["end"] });
    }
}

void EditorWindow::setTheme(bool light) {
    setSampleEditorTheme(processor, light);
    selector->palette = Theme(light);
    selector->repaint();
    if (auto* editor = dynamic_cast<ParameterEditor*>(getContentComponent())) {
        editor->setTheme(selector->palette);
    }
}

}
