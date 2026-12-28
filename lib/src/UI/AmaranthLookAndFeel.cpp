#include "AmaranthLookAndFeel.h"
#include "ButtonPainting.h"

#include <utility>
#include <App/AppConstants.h>
#include <Util/Util.h>

#include "MiscGraphics.h"
#include "Presentation/ComboBoxPresentation.h"
#include "Presentation/TickBoxPresentation.h"
#include "Presentation/CornerResizePresentation.h"
#include "Presentation/FileBrowserPresentation.h"
#include "Presentation/PopupMenuPresentation.h"
#include "Presentation/ScrollbarPresentation.h"
#include "Presentation/TableHeaderPresentation.h"
#include "Presentation/TextEditorPresentation.h"
#include "../App/Settings.h"
#include "../App/SingletonRepo.h"
#include "../UI/IConsole.h"
#include "../Definitions.h"

AmaranthLookAndFeel::AmaranthLookAndFeel() :
        AmaranthLookAndFeel(nullptr) {
}

AmaranthLookAndFeel::AmaranthLookAndFeel(
        SingletonRepo* repo,
        bool installAsDefault) :
        SingletonAccessor(repo, "AmaranthLookAndFeel") {
    Colour textColour(Colour::greyLevel(0.7f));
    Colour darkGrey(Colour::greyLevel(0.13f));

    const auto editor = TextEditorPresentation::defaultColours();
    setColour(CaretComponent::caretColourId, editor.caret);
    setColour(FileChooserDialogBox::titleTextColourId, FileBrowserPresentation::headerInk());
    setColour(MidiKeyboardComponent::whiteNoteColourId, Colours::black);
    setColour(ResizableWindow::backgroundColourId, Colours::black);
    setColour(DocumentWindow::textColourId, Colour::greyLevel(0.65f));

    setColour(ComboBox::backgroundColourId, darkGrey);
    setColour(ComboBox::textColourId, textColour);
    setColour(ComboBox::arrowColourId, textColour);
    setColour(ComboBox::buttonColourId, darkGrey);
    setColour(ComboBox::outlineColourId, Colours::black);

    setColour(Label::textColourId, textColour);

    setColour(PopupMenu::backgroundColourId, Colours::black);
    setColour(PopupMenu::textColourId, textColour);
    setColour(PopupMenu::headerTextColourId, Colours::grey);
    setColour(PopupMenu::highlightedBackgroundColourId, Colours::black.withAlpha(0.7f));

    setColour(AlertWindow::backgroundColourId, darkGrey);
    setColour(AlertWindow::textColourId, textColour);
    setColour(AlertWindow::outlineColourId, Colour::greyLevel(0.3));

    setColour(TextEditor::focusedOutlineColourId, editor.focusedOutline);
    setColour(TextEditor::textColourId, editor.text);
    setColour(TextEditor::highlightColourId, editor.selection);
    setColour(TextEditor::highlightedTextColourId, editor.selectedText);
    setColour(TextEditor::outlineColourId, editor.outline);
    setColour(TextEditor::backgroundColourId, editor.background);
    setColour(TextEditor::shadowColourId, editor.shadow);
    setColour(TextButton::buttonColourId, Colours::grey);

    setColour(ListBox::textColourId, textColour);
    setColour(ListBox::backgroundColourId, Colours::transparentBlack);

    setColour(DirectoryContentsDisplayComponent::highlightColourId, Colour::greyLevel(0.22f));
    setColour(DirectoryContentsDisplayComponent::textColourId, textColour);
    setColour(DirectoryContentsDisplayComponent::highlightedTextColourId, Colour::greyLevel(0.86f));

    setColour(FileBrowserComponent::currentPathBoxBackgroundColourId, darkGrey);
    setColour(FileBrowserComponent::currentPathBoxTextColourId, textColour);
    setColour(FileBrowserComponent::currentPathBoxArrowColourId, Colour::greyLevel(0.56f));
    setColour(FileBrowserComponent::filenameBoxBackgroundColourId, darkGrey);
    setColour(FileBrowserComponent::filenameBoxTextColourId, textColour);

    if (installAsDefault) {
        setDefaultLookAndFeel(this);
    }
}

std::unique_ptr<SingletonRepo> AmaranthLookAndFeel::createStandaloneUiRepo(
        const String& companyName,
        const String& projectName) {
    auto repo = std::make_unique<SingletonRepo>();
    repo->setSuppressAudioDeviceInit(true);
    repo->setSuppressSavableAutoRegistration(true);

    repo->add(new MiscGraphics(repo.get()), -500);
    repo->add(new AppConstants(repo.get()), -400);
    repo->add(new Settings(repo.get()), -200);

    const String fontFace = platformSplit("Verdana", "Helvetica", "Ubuntu");
    repo->get<AppConstants>("AppConstants").setConstant(Constants::FontFace, fontFace);

    const String path = platformSplit(
        "/" + companyName + "/" + projectName,
        "/Application Support/" + companyName + "/" + projectName,
        "/" + companyName + "/" + projectName
    );
    repo->get<Settings>("Settings").setPropertiesPath(path);

    repo->init();
    return repo;
}

void AmaranthLookAndFeel::init() {
    arrowImg = getObj(MiscGraphics).getIcon(7, 6);
}

void AmaranthLookAndFeel::drawScrollbar(
        Graphics& g,
        ScrollBar& scrollbar,
        int xi, int yi, int width, int height,
        bool isScrollbarVertical,
        int thumbStartPosition,
        int thumbSize, bool /*isMouseOver*/, bool /*isMouseDown*/) {
    ScrollbarPresentation::draw(g, ScrollbarPresentation::frame(
            { xi, yi, width, height }, isScrollbarVertical, thumbStartPosition, thumbSize));
}

void AmaranthLookAndFeel::drawScrollbarButton(
        Graphics& g, ScrollBar& scrollbar,
        int width, int height, int buttonDirection,
        bool isScrollbarVertical, bool isMouseOverButton,
        bool isButtonDown) {
    enum Directions {
        VertUp, HorzDown, VertDown, HorzUp
    };

    bool isVertDown = buttonDirection == VertDown;
    g.fillAll(Colour::greyLevel(0.23f));
    g.setColour(Colour::greyLevel(0.09f));
    g.drawRect(0, isVertDown ? -1 : 0, width, height + (isVertDown ? 1 : 0), 1);

    Path p;
    Colour triangleColour(Colour::greyLevel(0.35f));

    if (buttonDirection == VertUp)
        p.addTriangle(
                width * 0.5f, height * 0.2f, width * 0.1f,
                height * 0.7f, width * 0.9f, height * 0.7f);
    else if (buttonDirection == HorzDown)
        p.addTriangle(
                width * 0.6f, height * 0.5f, width * 0.2f,
                height * 0.2f, width * 0.2f, height * 0.8f);
    else if (buttonDirection == VertDown)
        p.addTriangle(
                width * 0.5f, height * 0.8f, width * 0.1f,
                height * 0.3f, width * 0.9f, height * 0.3f);
    else if (buttonDirection == HorzUp)
        p.addTriangle(
                width * 0.3f, height * 0.5f, width * 0.7f,
                height * 0.2f, width * 0.7f, height * 0.8f);

    p.scaleToFit(3, height / 2 - 3, width - 6, 6, false);
    g.setColour(isButtonDown ? triangleColour.contrasting(0.2f) : triangleColour);
    g.fillPath(p);

    g.setColour(Colour(0x80000000));
    g.strokePath(p, PathStrokeType(0.5f));
}

void AmaranthLookAndFeel::drawFileBrowserRow(
        Graphics& g, int width, int height,
        const File&,
        const String& filename, Image* icon,
        const String& fileSizeDescription,
        const String& fileTimeDescription,
        const bool isDirectory, const bool isItemSelected, const int itemIndex,
        DirectoryContentsDisplayComponent&) {
    const auto frame = FileBrowserPresentation::row(width, height, isDirectory, isItemSelected, itemIndex);
    const auto detailFont = frame.columns && getSingletonRepo() != nullptr
            ? *getObj(MiscGraphics).getSilkscreen() : Font(FontOptions(10));
    FileBrowserPresentation::paintRow(g, frame, filename, fileSizeDescription, fileTimeDescription, detailFont);
}

void AmaranthLookAndFeel::drawButtonBackground(Graphics& g,
                                               Button& button,
                                               const Colour& backgroundColour,
                                               bool isMouseOverButton,
                                               bool isButtonDown) {

    Amaranth::paintButtonBackground(g, button, isMouseOverButton);
}

void AmaranthLookAndFeel::drawButtonText(Graphics& g,
                                         TextButton& button,
                                         bool isMouseOverButton,
                                         bool isButtonDown) {
    Amaranth::paintButtonText(g, button);
}

void AmaranthLookAndFeel::drawGlassLozenge(Graphics& g,
                                           float x, float y,
                                           float width, float height,
                                           const Colour& colour,
                                           float outlineThickness,
                                           float cornerSize,
                                           bool flatOnLeft, bool flatOnRight,
                                           bool flatOnTop, bool flatOnBottom) noexcept {

    if (width <= outlineThickness || height <= outlineThickness) {
        return;
    }

    const float cs = cornerSize < 0 ? jmin(width * 0.3f, height * 0.3f) : cornerSize;

    Path outline;
    createRoundedPath(outline, x, y, width, height, cs,
                      !(flatOnLeft || flatOnTop),
                      !(flatOnRight || flatOnTop),
                      !(flatOnLeft || flatOnBottom),
                      !(flatOnRight || flatOnBottom));

    g.setColour(colour);
    g.fillPath(outline);

    g.setColour(Colour::greyLevel(0.64f));
    g.strokePath(outline, PathStrokeType(outlineThickness));
}

void AmaranthLookAndFeel::createRoundedPath(Path& p,
                                            const float x, const float y,
                                            const float w, const float h,
                                            const float cs,
                                            const bool curveTopLeft, const bool curveTopRight,
                                            const bool curveBottomLeft, const bool curveBottomRight) noexcept {
    const float cs2 = 2.0f * cs;
    const float pi = MathConstants<float>::pi;

    if (curveTopLeft) {
        p.startNewSubPath(x, y + cs);
        p.addArc(x, y, cs2, cs2, pi * 1.5f, pi * 2.0f);
    } else {
        p.startNewSubPath(x, y);
    }

    if (curveTopRight) {
        p.lineTo(x + w - cs, y);
        p.addArc(x + w - cs2, y, cs2, cs2, 0.0f, pi * 0.5f);
    } else {
        p.lineTo(x + w, y);
    }

    if (curveBottomRight) {
        p.lineTo(x + w, y + h - cs);
        p.addArc(x + w - cs2, y + h - cs2, cs2, cs2, pi * 0.5f, pi);
    } else {
        p.lineTo(x + w, y + h);
    }

    if (curveBottomLeft) {
        p.lineTo(x + cs, y + h);
        p.addArc(x, y + h - cs2, cs2, cs2, pi, pi * 1.5f);
    } else {
        p.lineTo(x, y + h);
    }

    p.closeSubPath();
}

class DocumentWindowButton :
        public Button,
        public SingletonAccessor {
public:
    DocumentWindowButton(SingletonRepo* repo,
                         const String& name, const Colour& col,
                         Path normalShape_,
                         Path toggledShape_) noexcept
            : Button(name),
              SingletonAccessor(repo, name),
              colour(col),
              normalShape(std::move(normalShape_)),
              toggledShape(std::move(toggledShape_)) {
    }

    ~DocumentWindowButton() override = default;

    void paintButton(Graphics& g, bool isMouseOverButton, bool isButtonDown) override {
        float alpha = isMouseOverButton ? (isButtonDown ? 1.0f : 0.8f) : 0.55f;

        if (!isEnabled()) {
            alpha *= 0.5f;
        }

        Rectangle<float> r(1, 0, getWidth() - 2, getHeight());

        g.setGradientFill(ColourGradient(colour.brighter(0.2f).withAlpha(alpha), r.getX() + 5, r.getY() + 5,
                                         colour.withAlpha(alpha), r.getX() + 26, r.getY() + 20, true));
        g.fillRoundedRectangle(r, 1.f);
        g.setColour(colour.brighter(0.1f));
        g.drawRoundedRectangle(r.translated(0.5f, 0.f), 2.f, 1.f);

        Path& p = getToggleState() ? toggledShape : normalShape;

        const AffineTransform t(p.getTransformToScaleToFit(8, 6, getWidth() - 14, getHeight() - 12, true));

        g.setColour(Colours::black.withAlpha(alpha * 0.9f));
        g.fillPath(p, t);
    }

    void mouseEnter(const MouseEvent& e) override {
        Button::mouseEnter(e);

        repo->getConsole().write(getButtonText());
        repo->getConsole().setMouseUsage(true, false, false, true);
    }

    juce_UseDebuggingNewOperator;

private:
    Colour colour;
    Path normalShape, toggledShape;

    DocumentWindowButton(const DocumentWindowButton&) = delete;
    DocumentWindowButton& operator=(const DocumentWindowButton&);
};


Button* AmaranthLookAndFeel::createDocumentWindowButton(int buttonType) {
    Path shape;
    const float crossThickness = 0.25f;

    if (buttonType == DocumentWindow::closeButton) {
        shape.addLineSegment(Line(0.0f, 0.0f, 1.0f, 1.0f), crossThickness * 1.4f);
        shape.addLineSegment(Line(1.0f, 0.0f, 0.0f, 1.0f), crossThickness * 1.4f);

        return new DocumentWindowButton(repo, "Close", Colour(0xff7d3524), shape, shape);
    }

    if (buttonType == DocumentWindow::minimiseButton) {
        shape.addLineSegment(Line(0.0f, 0.5f, 1.0f, 0.5f), crossThickness);

        return new DocumentWindowButton(repo, "Minimise", Colour(0xff2a2a2a), shape, shape);
    }

    if (buttonType == DocumentWindow::maximiseButton) {
        shape.addLineSegment(Line(0.5f, 0.0f, 0.5f, 1.0f), crossThickness);
        shape.addLineSegment(Line(0.0f, 0.5f, 1.0f, 0.5f), crossThickness);

        Path fullscreenShape;
        fullscreenShape.startNewSubPath(45.0f, 100.0f);
        fullscreenShape.lineTo(0.0f, 100.0f);
        fullscreenShape.lineTo(0.0f, 0.0f);
        fullscreenShape.lineTo(100.0f, 0.0f);
        fullscreenShape.lineTo(100.0f, 45.0f);
        fullscreenShape.addRectangle(45.0f, 45.0f, 100.0f, 100.0f);
        PathStrokeType(30.0f).createStrokedPath(fullscreenShape, fullscreenShape);

        return new DocumentWindowButton(repo, "Cycle Window Size", Colour(0xff7f5506), shape, fullscreenShape);
    }

    jassertfalse;
    return nullptr;
}

void AmaranthLookAndFeel::positionDocumentWindowButtons(DocumentWindow&,
                                                        int titleBarX,
                                                        int titleBarY,
                                                        int titleBarW,
                                                        int titleBarH,
                                                        Button* minimiseButton,
                                                        Button* maximiseButton,
                                                        Button* closeButton,
                                                        bool positionTitleBarButtonsOnLeft) {
    const int buttonW = 24.f;
    const int closeButtonW = 35.f;

    int x = positionTitleBarButtonsOnLeft
                ? titleBarX
                : titleBarX + titleBarW - closeButtonW;

    if (closeButton != nullptr) {
        closeButton->setBounds(x, titleBarY, closeButtonW, titleBarH);
        x += positionTitleBarButtonsOnLeft ? closeButtonW : -(buttonW); // + buttonW / 8
    }

    if (positionTitleBarButtonsOnLeft) {
        std::swap(minimiseButton, maximiseButton);
    }

    if (maximiseButton != nullptr) {
        maximiseButton->setBounds(x, titleBarY, buttonW, titleBarH);
        x += positionTitleBarButtonsOnLeft ? buttonW : -buttonW;
    }

    if (minimiseButton != nullptr) {
        minimiseButton->setBounds(x, titleBarY, buttonW, titleBarH);
    }
}

Button* AmaranthLookAndFeel::createFileBrowserGoUpButton() {
    auto* goUpButton = new DrawableButton("up", DrawableButton::ImageOnButtonBackground);

    DrawablePath arrowImage;
    arrowImage.setFill(FileBrowserPresentation::goUpArrowInk());
    arrowImage.setPath(FileBrowserPresentation::goUpArrow());

    goUpButton->setImages(&arrowImage);

    return goUpButton;
}

void AmaranthLookAndFeel::fillResizableWindowBackground(Graphics& g, int w, int h,
                                                        const BorderSize<int>& border,
                                                        ResizableWindow& window) {
//  if(w > 700 || h > 700)
//  {
    g.fillAll(Colours::black);
//      return;
//  }
//
//  Image& bg = getObj(MiscGraphics).getImage(MiscGraphics::blackgroundImg);
//  g.drawImage(bg, 0, 0, w, h, 0, 0, bg.getWidth(), bg.getHeight(), false);
//  g.setColour(Colours::black);
//  g.drawRect(0, 0, w, h, 1);
}


void AmaranthLookAndFeel::drawTextEditorOutline(Graphics& g, int width, int height, TextEditor& textEditor) {
    TextEditorPresentation::paintOutline(g, TextEditorPresentation::outline(width, height,
            textEditor.isEnabled(), textEditor.hasKeyboardFocus(true), textEditor.isReadOnly(),
            textEditor.findColour(TextEditor::outlineColourId),
            textEditor.findColour(TextEditor::focusedOutlineColourId),
            textEditor.findColour(TextEditor::shadowColourId)));
}

void AmaranthLookAndFeel::drawLevelMeter(Graphics& g, int width, int height, float level) {
    g.setColour(Colour(0xff1F252a));
    g.fillRoundedRectangle(0.0f, 0.0f, (float) width, (float) height, 3.0f);
    g.setColour(Colours::black.withAlpha(0.2f));
    g.drawRoundedRectangle(1.0f, 1.0f, width - 2.0f, height - 2.0f, 3.0f, 1.0f);

    const int totalBlocks = 20;
    const int numBlocks = roundToInt(totalBlocks * level);
    const float w = (width - 6.0f) / (float) totalBlocks;

    for (int i = 0; i < totalBlocks; ++i) {
        if (i >= numBlocks) {
            g.setColour(Colour(20, 22, 25));
        } else {
            g.setColour(i < totalBlocks - 1 ? Colours::blue.withSaturation(0.3f) : Colours::red);
        }

        g.fillRect(3.0f + i * w + w * 0.1f, 3.0f, w * 0.8f, height - 6.0f);
    }
}

int AmaranthLookAndFeel::getDefaultMenuBarHeight() {
    return 25;
}

void AmaranthLookAndFeel::drawMenuBarBackground(Graphics& g,
                                                int width, int height, bool isMouseOverBar,
                                                MenuBarComponent& menuBar) {
    g.fillAll(Colour::greyLevel(0.1f));
//  Image& bg = getObj(MiscGraphics).getImage(MiscGraphics::blackgroundImg);
//  g.drawImage(bg, 0, 0, width, height, 0, 0, bg.getWidth(), bg.getHeight?());
}

Font AmaranthLookAndFeel::getMenuBarFont(MenuBarComponent& menuBar, int itemIndex, const String& itemText) {
    return FontOptions(15);
}

void AmaranthLookAndFeel::drawPopupMenuBackground(Graphics& g, int width, int height) {
    PopupMenuPresentation::paintBackground(g, PopupMenuPresentation::background(width, height,
            getSetting(LastPopupClickedHorz) == 1));
}

void AmaranthLookAndFeel::drawTableHeaderBackground(Graphics& g, TableHeaderComponent& header) {
    g.fillAll(TableHeaderPresentation::background());
}

void AmaranthLookAndFeel::drawTableHeaderColumn(Graphics& g, TableHeaderComponent&, const String& columnName,
                                                int /*columnId*/,
                                                int width, int height, bool isMouseOver, bool isMouseDown,
                                                int columnFlags) {
    const bool sorted = (columnFlags & (TableHeaderComponent::sortedForwards | TableHeaderComponent::sortedBackwards)) != 0;
    const bool ascending = (columnFlags & TableHeaderComponent::sortedForwards) != 0;
    TableHeaderPresentation::paintColumn(g, TableHeaderPresentation::column(columnName, width, height,
            isMouseOver, isMouseDown, sorted, ascending));
}

void AmaranthLookAndFeel::drawPopupMenuItem(Graphics& g,
                                            const Rectangle<int>& area,
                                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
                                            bool hasSubMenu,
                                            const String& text, const String& shortcutKeyText,
                                            const Drawable* image,
                                            const Colour* textColourToUse) {
    const auto textInk = textColourToUse != nullptr ? *textColourToUse : findColour(PopupMenu::textColourId);
    const auto frame = PopupMenuPresentation::row(area, isSeparator, isActive, isHighlighted,
            isTicked, hasSubMenu, image != nullptr, getPopupMenuFont(), textInk,
            findColour(PopupMenu::highlightedBackgroundColourId), findColour(PopupMenu::highlightedTextColourId));
    const auto tick = frame.ticked ? getTickShape(frame.tickSize) : Path {};
    PopupMenuPresentation::paintRow(g, frame, text, shortcutKeyText, image, tick);
}

//==============================================================================
void AmaranthLookAndFeel::drawComboBox(Graphics& g, int width, int height,
                                       const bool isButtonDown,
                                       int buttonX, int buttonY,
                                       int buttonW, int buttonH,
                                       ComboBox& box) {
    juce::ignoreUnused(isButtonDown, buttonX, buttonY, buttonW, buttonH);
    const ComboBoxPresentation::Spec spec { box.getProperties().contains("indexedCombo"),
        box.getProperties().contains("compactIndexedCombo"), box.getProperties().contains("iconOnlyCombo") };
    ComboBoxPresentation::paint(g, ComboBoxPresentation::frame(width, height, spec),
            box.findColour(ComboBox::backgroundColourId), box.findColour(ComboBox::outlineColourId));
}

void AmaranthLookAndFeel::positionComboBoxText(ComboBox& box, Label& label) {
    const ComboBoxPresentation::Spec spec { box.getProperties().contains("indexedCombo"),
        box.getProperties().contains("compactIndexedCombo"), box.getProperties().contains("iconOnlyCombo") };
    label.setBounds(ComboBoxPresentation::frame(box.getWidth(), box.getHeight(), spec).textBounds);
    Font font = getComboBoxFont(box);
    font.setHeight(ComboBoxPresentation::textFontHeight(ComboBoxPresentation::defaultFontHeight(box.getHeight()), spec));
    label.setFont(font);
}


int AmaranthLookAndFeel::getMenuWindowFlags() {
    return 0;
}

void AmaranthLookAndFeel::drawAlertBox(Graphics& g, AlertWindow& alert, const Rectangle<int>& textArea,
                                       TextLayout& textLayout) {
    g.fillAll(Colour::greyLevel(0.02f));
    g.setColour(alert.findColour(AlertWindow::backgroundColourId).withAlpha(0.95f));
    g.fillRect(alert.getLocalBounds().reduced(2));

    int iconSpaceUsed = 0;
    Justification alignment(Justification::horizontallyCentred);

    const int iconWidth = 30;
    int iconSize = jmin(iconWidth + 20, alert.getHeight() + 10);

    if (alert.containsAnyExtraComponents() || alert.getNumButtons() > 2)
        iconSize = jmin(iconSize, textArea.getHeight() + 50);

    const Rectangle iconRect(30, 30, iconSize, iconSize);

    if (alert.getAlertType() != AlertWindow::NoIcon) {
        Path icon;
        uint32 colour;
        char character;

        if (alert.getAlertType() == AlertWindow::WarningIcon) {
            colour = 0x55ff5555;
            character = '!';

            icon.addTriangle(iconRect.getX() + iconRect.getWidth() * 0.5f, (float) iconRect.getY(),
                             (float) iconRect.getRight(), (float) iconRect.getBottom(),
                             (float) iconRect.getX(), (float) iconRect.getBottom());

            icon = icon.createPathWithRoundedCorners(5.0f);
        } else {
            colour = alert.getAlertType() == AlertWindow::InfoIcon ? 0x605555ff : 0x40b69900;
            character = alert.getAlertType() == AlertWindow::InfoIcon ? 'i' : '?';

            icon.addEllipse((float) iconRect.getX(), (float) iconRect.getY(),
                            (float) iconRect.getWidth(), (float) iconRect.getHeight());
        }

        GlyphArrangement ga;
        ga.addFittedText(Font(FontOptions(iconRect.getHeight() * 0.9f, Font::bold)),
                         String::charToString(character),
                         (float) iconRect.getX(), (float) iconRect.getY(),
                         (float) iconRect.getWidth(), (float) iconRect.getHeight(),
                         Justification::centred, false);
        ga.createPath(icon);

        icon.setUsingNonZeroWinding(false);
        g.setColour(Colour(colour));
        g.fillPath(icon);

        iconSpaceUsed = iconWidth * 3;
        alignment = Justification::left;
    }

    g.setColour(alert.findColour(AlertWindow::textColourId));

    Rectangle<float> r = textArea.toFloat();
    r.removeFromLeft(iconSpaceUsed);
    textLayout.draw(g, r);

    g.setColour(alert.findColour(AlertWindow::outlineColourId));
    g.drawRect(0, 0, alert.getWidth(), alert.getHeight());
}

void AmaranthLookAndFeel::drawLabel(Graphics& g, Label& label) {
    if (auto* comboBox = dynamic_cast<ComboBox*>(label.getParentComponent())) {
        if (!comboBox->getProperties().contains("indexedCombo")
            && (comboBox->getProperties().contains("iconOnlyCombo") || comboBox->getWidth() <= 32)) {
            return;
        }
    }

    Colour textColour(Colour::greyLevel(0.64f));

    label.setColour(TextEditor::textColourId, textColour);

    g.fillAll(label.findColour(Label::backgroundColourId));

    if (!label.isBeingEdited()) {
        const float alpha = label.isEnabled() ? 1.0f : 0.5f;
        const Font font(getLabelFont(label));

        g.setColour(label.findColour(Label::textColourId).withMultipliedAlpha(alpha));
        g.setFont(font);

        Rectangle textArea(label.getBorderSize().subtractedFrom(label.getLocalBounds()));

        g.drawFittedText(label.getText(), textArea, label.getJustificationType(),
                         jmax(1, (int) (textArea.getHeight() / font.getHeight())),
                         label.getMinimumHorizontalScale());

        g.setColour(label.findColour(Label::outlineColourId).withMultipliedAlpha(alpha));
        g.drawRect(0, 0, label.getWidth(), label.getHeight());
    } else if (label.isEnabled()) {
        label.setColour(Label::textColourId, textColour);
        g.setColour(textColour);
        g.drawRect(0, 0, label.getWidth(), label.getHeight());
    }
}

void AmaranthLookAndFeel::drawCornerResizer(Graphics& g,
                                            int w, int h,
                                            bool /*isMouseOver*/,
                                            bool /*isMouseDragging*/) {
    CornerResizePresentation::paint(g, CornerResizePresentation::frame(w, h));
}

void AmaranthLookAndFeel::drawTickBox(Graphics& g, Component& component,
                                      float x, float y, float w, float h,
                                      bool ticked, bool isEnabled,
                                      bool isMouseOverButton, bool isButtonDown) {
    juce::ignoreUnused(component, isEnabled, isMouseOverButton, isButtonDown);
    const auto frame = TickBoxPresentation::frame({ x, y, w, h });
    g.setColour(frame.ink);
    g.drawRoundedRectangle(frame.outline, frame.radius, frame.thickness);
    if (ticked) {
        g.fillRect(frame.fill);
    }
}

void AmaranthLookAndFeel::drawCallOutBoxBackground(CallOutBox& box, Graphics& g,
                                                   const Path& path, Image& cachedImage) {
    drawCallOutBoxBackground(g, path);
}

void AmaranthLookAndFeel::drawCallOutBoxBackground(Graphics& g, const Path& path) {
    PopupMenuPresentation::paintCallout(g, PopupMenuPresentation::callout(path));
}

void AmaranthLookAndFeel::layoutFileBrowserComponent(FileBrowserComponent& browserComp,
                                                     DirectoryContentsDisplayComponent* fileListComponent,
                                                     FilePreviewComponent* previewComp,
                                                     ComboBox* currentPathBox,
                                                     TextEditor* filenameBox,
                                                     Button* goUpButton) {
    auto* list = dynamic_cast<Component*>(fileListComponent);
    const auto frame = FileBrowserPresentation::frame(browserComp.getWidth(), browserComp.getHeight(),
            list != nullptr, previewComp != nullptr);
    if (previewComp != nullptr) {
        previewComp->setBounds(frame.preview);
    }
    currentPathBox->setBounds(frame.path);
    goUpButton->setBounds(frame.up);
    if (list != nullptr) {
        list->setBounds(frame.list);
    }
    filenameBox->setBounds(frame.filename);
}

int AmaranthLookAndFeel::getMenuBarItemWidth(MenuBarComponent& menuBar, int itemIndex, const String& itemText) {
    return Util::getStringWidth(getMenuBarFont(menuBar, itemIndex, itemText), itemText) + menuBar.getHeight() -
           (menuBar.getWidth() <= 250 ? menuBar.getHeight() / 2 : 0);
}

Path AmaranthLookAndFeel::getTickShape(float height) {
    return PopupMenuPresentation::tickShape(height);
}
