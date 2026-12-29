#include "UI/PresetPackMenu.h"

#include "UI/CanvasChromePalette.h"
#include "UI/PresetBrowserComponents.h"

namespace CycleV2 {

using namespace juce;

namespace {

constexpr int rowHeight = 30;
constexpr int panelWidth = 284;

class PackOption final : public Button {
public:
    PackOption(const String& label, const String& path, bool checked) :
            Button  (label)
        ,   pack    (path)
        ,   current (checked) {
        setComponentID("presetBrowser.option." + (pack.isEmpty() ? label : pack));
        setMouseCursor(MouseCursor::PointingHandCursor);
        if (pack.isNotEmpty()) {
            setTooltip(pack.replace("/", " / "));
        }
    }

    void paintButton(Graphics& g, bool hovered, bool down) override {
        using namespace CanvasChromePalette;
        auto area = getLocalBounds().reduced(0, 1);
        if (current || hovered || down || hasKeyboardFocus(false)) {
            g.setColour(focus.withAlpha(down ? 0.25f : 0.14f));
            g.fillRoundedRectangle(area.toFloat(), 4.f);
        }
        area.reduce(10, 0);
        if (pack.isNotEmpty()) {
            area.removeFromLeft(jmin(96, pack.retainCharacters("/").length() * 16));
            g.setColour(current ? focus : navigationAccent);
            PresetBrowserPainting::drawFolder(g, area.removeFromLeft(16).toFloat());
            area.removeFromLeft(8);
        }
        if (current) {
            auto mark = area.removeFromRight(15).toFloat().withSizeKeepingCentre(12.f, 10.f);
            Path tick;
            tick.startNewSubPath(mark.getX(), mark.getCentreY());
            tick.lineTo(mark.getX() + 4.f, mark.getCentreY() + 4.f);
            tick.lineTo(mark.getRight(), mark.getY() + 1.f);
            g.strokePath(tick, PathStrokeType(1.4f));
        }
        g.setColour(current || getButtonText().startsWith("+") ? focus : CanvasChromePalette::text);
        g.setFont(FontOptions().withPointHeight(12.f));
        g.drawText(getButtonText(), area, Justification::centredLeft);
    }

private:
    String pack;
    bool current;
};

}

PresetPackMenu::PresetPackMenu(PresetPacks& library) :
        packs (library)
    ,   close ("Close", CanvasChromePalette::mutedText, CanvasChromePalette::text, CanvasChromePalette::focus) {
    Path cross;
    cross.addLineSegment({ 0.f, 0.f, 9.f, 9.f }, 1.4f);
    cross.addLineSegment({ 9.f, 0.f, 0.f, 9.f }, 1.4f);
    cross.setUsingNonZeroWinding(true);
    close.setShape(cross, false, true, false);
    close.setBorderSize({ 9, 11, 9, 11 });
    close.setTooltip("Close");
    setComponentID("presetBrowser.packMenu");
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    viewport.setViewedComponent(&list, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    addChildComponent(viewport);
    name.setComponentID("presetBrowser.packName");
    name.setInputRestrictions(48);
    name.setJustification(Justification::centredLeft);
    name.setIndents(7, 0);
    name.setBorder({ 0, 0, 2, 4 });
    name.setFont(FontOptions().withPointHeight(13.f));
    name.setColour(TextEditor::backgroundColourId, CanvasChromePalette::canvasBackground);
    name.setColour(TextEditor::textColourId, CanvasChromePalette::text);
    name.setColour(TextEditor::focusedOutlineColourId, CanvasChromePalette::focus);
    name.onReturnKey = [this] { submit(); };
    name.onEscapeKey = [this] { dismiss(); };
    addChildComponent(name);
    parentPack.setComponentID("presetBrowser.packParent");
    parentPack.setColour(ComboBox::backgroundColourId, CanvasChromePalette::canvasBackground);
    parentPack.setColour(ComboBox::outlineColourId, CanvasChromePalette::strongBorder);
    parentPack.setColour(ComboBox::textColourId, CanvasChromePalette::text);
    addChildComponent(parentPack);
    save.setComponentID("presetBrowser.packSave");
    save.setColour(TextButton::buttonColourId, CanvasChromePalette::focus);
    save.setColour(TextButton::buttonOnColourId, CanvasChromePalette::focus);
    save.setColour(TextButton::textColourOffId, CanvasChromePalette::canvasBackground);
    save.onClick = [this] { submit(); };
    addChildComponent(save);
    cancel.getProperties().set("quietAction", true);
    for (Button* button : std::initializer_list<Button*> { &cancel, &close }) {
        button->onClick = [this] { dismiss(); };
        addChildComponent(button);
    }
    error.setColour(Label::textColourId, CanvasChromePalette::destructive);
    error.setFont(FontOptions(13.f));
    addChildComponent(error);
}

void PresetPackMenu::begin(const String& title) {
    heading = title;
    for (auto* child : getChildren()) {
        child->setVisible(false);
    }
    error.setText({}, dontSendNotification);
    close.setVisible(true);
}

void PresetPackMenu::addRow(const String& label, std::function<void()> action,
        const String& path, bool current) {
    auto* button = rows.add(new PackOption(label, path, current));
    button->onClick = std::move(action);
    list.addAndMakeVisible(button);
}

void PresetPackMenu::show(int height) {
    const int left = preset == File() ? anchor.getRight() + 6 : anchor.getRight() - panelWidth;
    int top = anchor.getY();
    if (preset != File()) {
        top = anchor.getBottom() + 6;
        if (top + height > getHeight() - 6) {
            top = anchor.getY() - height - 6;
        }
    }
    panel = Rectangle<int>(left, top, panelWidth, height).constrainedWithin(getLocalBounds().reduced(6));
    close.setBounds(panel.getRight() - 36, panel.getY() + 5, 32, 28);
    setVisible(true);
    toFront(false);
    if (isShowing()) {
        grabKeyboardFocus();
    }
    repaint();
}

void PresetPackMenu::showRows() {
    const int separator = preset == File() ? 0 : 10;
    const int height = rows.size() * rowHeight + separator;
    show(jmin(height + 50, getHeight() - 14));
    viewport.setBounds(panel.reduced(6).withTrimmedTop(38));
    viewport.setVisible(true);
    const int width = viewport.getWidth() - (height > viewport.getHeight() ? 8 : 0);
    list.setSize(width, height);
    viewport.setViewPosition(0, 0);
    for (int i = 0; i < rows.size(); ++i) {
        rows[i]->setBounds(0, i * rowHeight + (i == rows.size() - 1 ? separator : 0), width, rowHeight);
    }
}

void PresetPackMenu::choose(const PresetLibraryRecord& record, Rectangle<int> target) {
    anchor = target;
    preset = record.file;
    source.clear();
    begin("Move " + record.name + " to...");
    rows.clear();
    for (const auto& path : packs.paths()) {
        addRow(path.fromLastOccurrenceOf("/", false, false), [this, path] {
            onSubmit(packs.assign(preset, path));
        }, path, path == record.presentation.pack);
    }
    addRow("+   New pack...", [this] { edit(Form::Create, "User"); });
    showRows();
}

void PresetPackMenu::manage(const String& path, const String& selected, Rectangle<int> target) {
    anchor = target;
    preset = File();
    source = path;
    if (source.isEmpty()) {
        edit(Form::Create, selected.isEmpty() ? "User" : selected);
        return;
    }
    begin(path.fromLastOccurrenceOf("/", false, false));
    rows.clear();
    addRow("+   New subpack...", [this] { edit(Form::Create, source); });
    if (!PresetPacks::isRoot(path)) {
        const auto parent = path.contains("/") ? path.upToLastOccurrenceOf("/", false, false) : String();
        addRow("Rename...", [this, parent] { edit(Form::Rename, parent); });
        addRow("Move pack...", [this, parent] { edit(Form::Move, parent); });
        if (packs.canRemove(path)) {
            addRow("Delete empty pack", [this] { onSubmit(packs.remove(source)); });
        }
    }
    showRows();
}

void PresetPackMenu::edit(Form next, const String& parent) {
    const auto destination = parent;
    form = next;
    begin(form == Form::Create ? "New pack" : form == Form::Rename ? "Rename pack" : "Move pack");
    show(form == Form::Create ? 228 : 166);
    auto area = panel.reduced(14, 0).withTrimmedTop(42);
    name.setText(form == Form::Create ? String() : source.fromLastOccurrenceOf("/", false, false), false);
    if (form != Form::Move) {
        area.removeFromTop(23);
        name.setBounds(area.removeFromTop(33));
        name.setVisible(true);
        area.removeFromTop(6);
    }
    destinations.clear();
    parentPack.clear(dontSendNotification);
    for (const auto& path : packs.paths()) {
        if (form != Form::Create && PresetPacks::contains(source, path)) {
            continue;
        }
        destinations.add(path);
        parentPack.addItem(path.replace("/", " / "), destinations.size());
    }
    parentPack.setSelectedItemIndex(destinations.indexOf(destination), dontSendNotification);
    if (form != Form::Rename) {
        area.removeFromTop(23);
        parentPack.setBounds(area.removeFromTop(33));
        parentPack.setVisible(true);
    }
    auto actions = area.withTrimmedBottom(11).removeFromBottom(30);
    save.setButtonText(form == Form::Rename ? "Rename" : form == Form::Move ? "Move pack"
            : preset == File() ? "Create pack" : "Create & move");
    save.setBounds(actions.removeFromRight(114));
    cancel.setBounds(actions.removeFromRight(72));
    error.setBounds(area.removeFromTop(25));
    for (Component* component : std::initializer_list<Component*> { &save, &cancel, &error }) {
        component->setVisible(true);
    }
    if (name.isShowing()) {
        name.grabKeyboardFocus();
        name.selectAll();
    }
}

void PresetPackMenu::submit() {
    const auto index = parentPack.getSelectedItemIndex();
    const auto parent = index < 0 ? String() : destinations[index];
    if (form != Form::Rename && parent.isEmpty()) {
        error.setText("Choose a parent pack.", dontSendNotification);
        return;
    }
    const auto result = form == Form::Create ? packs.create(parent, name.getText(), preset)
            : packs.relocate(source, parent, name.getText());
    if (result.failed()) {
        error.setText(result.getErrorMessage(), dontSendNotification);
    } else {
        onSubmit(result);
    }
}

void PresetPackMenu::paint(Graphics& g) {
    using namespace CanvasChromePalette;
    DropShadow(Colours::black.withAlpha(0.48f), 16, { 0, 5 }).drawForRectangle(g, panel);
    g.setColour(raisedSurface);
    g.fillRoundedRectangle(panel.toFloat(), 7.f);
    g.setColour(border);
    g.drawRoundedRectangle(panel.toFloat().reduced(0.5f), 7.f, 1.f);
    const auto title = panel.withHeight(38);
    g.drawHorizontalLine(title.getBottom(), panel.getX() + 6.f, panel.getRight() - 6.f);
    if (preset != File() && viewport.isVisible() && !viewport.getVerticalScrollBar().isVisible()) {
        g.drawHorizontalLine(panel.getBottom() - rowHeight - 11, panel.getX() + 6.f, panel.getRight() - 6.f);
    }
    g.setFont(FontOptions().withPointHeight(13.f).withStyle("Bold"));
    g.setColour(text);
    g.drawText(heading, title.withTrimmedLeft(14).withTrimmedRight(36), Justification::centredLeft);
    g.setFont(FontOptions().withPointHeight(11.f));
    g.setColour(navigationAccent);
    if (name.isVisible()) {
        g.drawText("Pack name", name.getBounds().translated(0, -22).withHeight(22), Justification::centredLeft);
    }
    if (parentPack.isVisible()) {
        g.drawText("Inside", parentPack.getBounds().translated(0, -22).withHeight(22), Justification::centredLeft);
    }
}

void PresetPackMenu::mouseDown(const MouseEvent& event) {
    if (!panel.contains(event.getPosition())) {
        dismiss();
    }
}

bool PresetPackMenu::keyPressed(const KeyPress& key) {
    if (key == KeyPress::escapeKey) {
        dismiss();
    } else if (viewport.isVisible() && (key == KeyPress::downKey || key == KeyPress::upKey)) {
        const int step = key == KeyPress::downKey ? 1 : -1;
        auto* current = dynamic_cast<Button*>(getCurrentlyFocusedComponent());
        const int selected = rows.indexOf(current);
        const int next = selected < 0 ? (step > 0 ? 0 : rows.size() - 1)
                : (selected + step + rows.size()) % rows.size();
        auto* row = rows[next];
        row->grabKeyboardFocus();
        if (!viewport.getViewArea().contains(row->getBounds())) {
            viewport.setViewPosition(0, row->getBounds().getCentreY() - viewport.getHeight() / 2);
        }
    }
    return true;
}

void PresetPackMenu::dismiss() {
    setVisible(false);
}

}
