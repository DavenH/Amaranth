#include "UI/SampleBrowser.h"

namespace Daw {

using namespace juce;

SampleBrowser::Search::Search() : TextEditor("Search samples") {
    setFont(FontOptions(15.f));
    setJustification(Justification::centredLeft);
    setIndents(0, 0);
    setBorder(BorderSize<int>(0, 32, 0, 10));
}

void SampleBrowser::Search::paint(Graphics& g) {
    const auto box = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(findColour(backgroundColourId));
    g.fillRoundedRectangle(box, 7.f);
    const bool focused = hasKeyboardFocus(true);
    g.setColour(findColour(focused ? focusedOutlineColourId : outlineColourId));
    g.drawRoundedRectangle(box, 7.f, 1.f);
    g.setColour(hint);
    const auto centre = Point<float>(17.f, box.getCentreY());
    g.drawEllipse(centre.x - 7.f, centre.y - 7.f, 10.5f, 10.5f, 1.6f);
    g.drawLine(centre.x + 2.f, centre.y + 2.f, centre.x + 7.f, centre.y + 7.f, 1.8f);
}

void SampleBrowser::Search::paintOverChildren(Graphics& g) {
    if (isEmpty() && !hasKeyboardFocus(true)) {
        g.setFont(getFont());
        g.setColour(hint);
        g.drawText("Search samples", getBorder().subtractedFrom(getLocalBounds()), Justification::centredLeft);
    }
}

void SampleBrowser::setTheme(const Theme& theme) {
    palette = theme;
    search.setColour(TextEditor::backgroundColourId, theme.insetBackground);
    search.setColour(TextEditor::textColourId, theme.text);
    search.setColour(TextEditor::outlineColourId, theme.border);
    search.setColour(TextEditor::focusedOutlineColourId, theme.copper);
    search.setColour(TextEditor::highlightColourId, theme.areaSelection);
    search.setColour(TextEditor::highlightedTextColourId, theme.text);
    search.setColour(CaretComponent::caretColourId, theme.text);
    search.hint = theme.mutedText;
    search.setOpaque(false);
    search.applyFontToAllText(search.getFont());
    for (auto* list : { &locations, &results }) {
        list->setColour(ListBox::backgroundColourId, Colours::transparentBlack);
        list->getVerticalScrollBar().setColour(ScrollBar::thumbColourId, theme.strongBorder);
    }
    for (auto* button : { &choose, &rescan, &dismiss, &star, &automatic, &restore }) {
        button->setColour(TextButton::buttonColourId, theme.raisedSurface);
    }
    send.setColour(TextButton::buttonColourId, theme.areaSelection);
    add.setColour(TextButton::buttonColourId, theme.areaSelection);
    listen.setColour(TextButton::buttonColourId, theme.rulerSurface);
    listen.setColour(TextButton::textColourOffId, theme.copper);
    level.setColour(Slider::thumbColourId, theme.text);
    level.setColour(Slider::trackColourId, theme.periwinkle);
    level.setColour(Slider::backgroundColourId, theme.border);
    level.setColour(Slider::textBoxTextColourId, theme.text);
    level.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    repaint();
}

void SampleBrowser::resized() {
    auto body = getLocalBounds();
    auto top = body.removeFromTop(44).reduced(10, 7);
    body.removeFromBottom(29);
    sidebar = body.removeFromLeft(jlimit(198, 290, getWidth() / 5));
    inspector = body.removeFromRight(jlimit(350, 570, getWidth() / 3));
    centre = body;
    auto left = top.removeFromLeft(sidebar.getWidth() - 10);
    choose.setBounds(left.removeFromLeft(jmin(152, left.getWidth() - 80)));
    rescan.setBounds(left.removeFromLeft(76).reduced(4, 0));
    search.setBounds(top.removeFromLeft(centre.getWidth()).reduced(10, 0));
    dismiss.setBounds(top.removeFromRight(68));
    top.removeFromRight(6);
    automatic.setBounds(top.removeFromRight(90));
    send.setBounds(top.removeFromRight(142).reduced(6, 0));
    restore.setBounds(send.getBounds());
    locations.setBounds(sidebar.withTrimmedTop(28).reduced(1, 0));
    results.setBounds(centre.withTrimmedTop(28).reduced(1, 0));
    auto box = inspector.reduced(13, 7);
    star.setBounds(box.removeFromTop(26).removeFromRight(84));
    box.removeFromTop(28);
    auto controls = box.removeFromBottom(30);
    listen.setBounds(controls.removeFromLeft(48));
    add.setBounds(controls.removeFromRight(139));
    level.setBounds(controls.reduced(4, 0));
    box.removeFromBottom(9);
    waveform = box;
}

static void rowBackground(Graphics& g, const Theme& theme, int w, int h, bool selected) {
    if (selected) {
        g.fillAll(theme.areaSelection);
        g.setColour(theme.copper);
        g.fillRect(0, 0, 3, h);
    } else {
        g.setColour(theme.border.withAlpha(0.26f));
        g.fillRect(9, h - 1, w - 18, 1);
    }
    g.setFont(selected ? Theme::boldFont(14.f) : Font(FontOptions(14.f)));
    g.setColour(theme.text);
}

void SampleBrowser::Folders::paintListBoxItem(int row, Graphics& g, int w, int h, bool selected) {
    if (!isPositiveAndBelow(row, getNumRows())) {
        return;
    }
    const auto& theme = owner.palette;
    rowBackground(g, theme, w, h, selected);
    static const StringArray labels { "All samples", "Favorites", "In project" };
    if (row < labels.size()) {
        g.drawText(labels[row], 12, 0, w - 24, h, Justification::centredLeft);
        return;
    }
    const auto& folder = owner.library.folders()[row - 3];
    const int depth = folder.length() - folder.removeCharacters(File::getSeparatorString()).length();
    const int x = 14 + jmin(5, depth) * 12;
    g.setColour(selected ? theme.text : theme.periwinkle);
    g.drawRect(x, h / 2 - 3, 12, 8, 1);
    g.fillRect(x, h / 2 - 5, 6, 2);
    const String count(owner.library.folderCount(row - 3));
    auto line = Rectangle<int>(x + 20, 0, w - x - 32, h);
    const auto number = line.removeFromRight(count.length() * 8);
    g.setColour(theme.text);
    g.drawText(folder.fromLastOccurrenceOf(File::getSeparatorString(), false, false),
            line.withTrimmedRight(10), Justification::centredLeft);
    g.setFont(FontOptions(13.f));
    g.setColour(selected ? theme.text.withMultipliedAlpha(0.75f) : theme.mutedText);
    g.drawText(count, number, Justification::centredRight);
}

static void columns(Graphics& g, Rectangle<int> area, const String& name, const String& folder, const String& type,
        Colour text, Colour secondary) {
    area.reduce(12, 0);
    const auto format = area.removeFromRight(58);
    const auto group = area.removeFromRight(area.getWidth() * 2 / 5);
    g.setColour(text);
    g.drawText(name, area.withTrimmedRight(6), Justification::centredLeft);
    g.setColour(secondary);
    g.drawText(folder, group, Justification::centredLeft);
    g.drawText(type, format, Justification::centredRight);
}

void SampleBrowser::paintListBoxItem(int row, Graphics& g, int w, int h, bool isSelected) {
    if (!isPositiveAndBelow(row, getNumRows())) {
        return;
    }
    const auto& item = library.at(row);
    rowBackground(g, palette, w, h, isSelected);
    auto name = library.name(item.file);
    if (library.starred(item.file)) {
        name = String::fromUTF8("★  ") + name;
    }
    columns(g, { 0, 0, w, h }, name,
            item.folder.fromLastOccurrenceOf(File::getSeparatorString(), false, false),
            library.format(item.file),
            palette.text, isSelected ? palette.text : palette.mutedText);
}

void SampleBrowser::paint(Graphics& g) {
    g.fillAll(palette.surface);
    g.setColour(palette.insetBackground);
    g.fillRect(centre);
    g.setColour(palette.rulerSurface);
    g.fillRect(sidebar.withHeight(28));
    g.fillRect(centre.withHeight(28));
    g.setColour(palette.border);
    for (int x : { centre.getX(), inspector.getX() }) {
        g.fillRect(x, sidebar.getY(), 1, sidebar.getHeight());
    }
    g.fillRect(0, sidebar.getBottom(), getWidth(), 1);
    g.setFont(Theme::boldFont(13.f));
    g.setColour(palette.text);
    const auto root = library.root();
    g.drawText(root == File() ? String("Library") : root.getFileName(), sidebar.withHeight(28).reduced(12, 0),
            Justification::centredLeft);
    columns(g, centre.withHeight(28).withTrimmedRight(9), "Sample", "Folder", "Type", palette.text, palette.text);
    g.setFont(FontOptions(14.f));
    const auto count = library.scanning() ? "Scanning   " + String(scanned)
            : library.paused() && locations.getSelectedRow() == 0 && search.isEmpty() ? String(scanned) + " indexed"
            : String(getNumRows()) + (getNumRows() == 1 ? " file" : " files");
    if (!restore.isVisible() && !send.isVisible()) {
        g.drawText(targetLane.isEmpty() ? count : targetLane + " sample",
                inspector.withY(0).withHeight(44).reduced(14, 0), Justification::centredLeft);
    }
    if (!getNumRows()) {
        g.setColour(palette.mutedText);
        g.drawText(library.scanning() ? "Reading folders..." : cancelled ? "Scan cancelled"
                : library.searching() ? "Searching..." : root == File() ? "Choose a folder to get started"
                : "No matching samples", centre, Justification::centred);
    }
    paintFooter(g);
    paintPreview(g);
}

void SampleBrowser::paintFooter(Graphics& g) {
    auto footer = getLocalBounds().removeFromBottom(28).reduced(12, 0);
    if (!g.clipRegionIntersects(footer)) {
        return;
    }
    const Font labelFont(FontOptions(13.f));
    const auto keyFont = Theme::boldFont(12.f);
    auto shortcut = [&](const String& key, const String& action) {
        g.setFont(labelFont);
        g.setColour(palette.mutedText);
        g.drawText(action, footer.removeFromRight(GlyphArrangement::getStringWidthInt(labelFont, action)),
                Justification::centred);
        footer.removeFromRight(6);
        auto cap = footer.removeFromRight(GlyphArrangement::getStringWidthInt(keyFont, key) + 12).reduced(0, 5);
        g.setColour(palette.border);
        g.drawRoundedRectangle(cap.toFloat().reduced(0.5f), 3.f, 1.f);
        g.setColour(palette.text);
        g.setFont(keyFont);
        g.drawText(key, cap, Justification::centred);
        footer.removeFromRight(18);
    };
    if (shortcuts == Shortcuts::Search) {
        shortcut("Esc", "Clear");
        shortcut("Return", "Preview");
    } else {
        shortcut("Esc", "Close");
        if (shortcuts == Shortcuts::Results) {
            shortcut("Return", targetLane.isEmpty() ? "Insert" : "Assign");
        }
        shortcut("Space", "Preview");
    }
    const auto root = library.root();
    const auto path = selected == File() ? root : selected;
    StringArray parts;
    for (auto file = path; file != File() && file.getParentDirectory() != file; file = file.getParentDirectory()) {
        parts.insert(0, file.getFileName());
        if (file == root) {
            break;
        }
    }
    g.setFont(labelFont);
    g.setColour(palette.mutedText);
    g.drawText(parts.joinIntoString(String::fromUTF8("  ›  ")), footer, Justification::centredLeft);
}

Rectangle<float> SampleBrowser::cursorBounds() const {
    const auto asset = source();
    if (!auditioning() || !asset || waveform.isEmpty()) {
        return {};
    }
    const double fraction = cursorSeconds * asset->rate / asset->samples->getNumSamples();
    const auto area = waveform.toFloat();
    const float x = area.getX() + (float) (fraction * area.getWidth());
    return area.withWidth(2.f).withX(jmin(x, area.getRight() - 2.f));
}

void SampleBrowser::setCursorSeconds(double seconds) {
    const auto previous = cursorBounds();
    if (auditioning() != (seconds >= 0.)) {
        listen.show(seconds < 0. ? Icon::Play : Icon::Stop);
    }
    cursorSeconds = seconds;
    const auto current = cursorBounds();
    if (previous != current) {
        repaint(previous.getSmallestIntegerContainer());
        repaint(current.getSmallestIntegerContainer());
    }
}

void SampleBrowser::paintPreview(Graphics& g) {
    if (!g.clipRegionIntersects(inspector)) {
        return;
    }
    auto box = inspector.reduced(13, 7);
    g.setColour(palette.text);
    g.setFont(Theme::boldFont(16.f));
    g.drawText(library.name(selected), box.removeFromTop(26).withTrimmedRight(88),
            Justification::centredLeft);
    const auto asset = source();
    g.setFont(FontOptions(13.f));
    g.setColour(palette.insetBackground);
    g.fillRect(waveform);
    if (!asset || error.isNotEmpty()) {
        g.setColour(error.isEmpty() ? palette.mutedText : palette.destructive);
        g.drawFittedText(error.isNotEmpty() ? error : selected == File() ? "Select a sample" : "Loading...",
                waveform.reduced(8), Justification::centred, 2);
        return;
    }
    const int frames = asset->samples->getNumSamples();
    g.setColour(palette.mutedText);
    auto details = box.removeFromTop(24);
    if (!region.isEmpty()) {
        g.setColour(palette.text);
        g.drawText(String(region.getLength() / asset->rate, 3) + " s selected", details.removeFromRight(112),
                Justification::centredRight);
        g.setColour(palette.mutedText);
    }
    g.drawText(String(frames / asset->rate, 3) + " s       " + String(asset->rate / 1000., 1) + " kHz       "
            + (asset->samples->getNumChannels() == 1 ? "Mono" : "Stereo"), details, Justification::centredLeft);
    const auto x = [&](int frame) {
        return waveform.getX() + roundToInt((double) frame * waveform.getWidth() / frames);
    };
    auto range = waveform.withLeft(x(region.getStart())).withRight(x(region.getEnd()));
    g.setColour(palette.areaSelection);
    g.fillRect(range);
    preview.beginPaint();
    preview.paint(g, asset, waveform, palette.periwinkle, 0., (double) frames / waveform.getWidth(), 1.f);
    g.setColour(palette.copper);
    if (!region.isEmpty()) {
        g.drawRect(range);
    }
    if (auditioning()) {
        g.fillRect(cursorBounds());
    }
}

}
