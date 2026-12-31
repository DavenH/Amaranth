#include "UI/NodeCanvas.h"
#include "UI/NodePaletteEntryIconRenderer.h"

#include <UI/HeadingFont.h>
#include "UI/CanvasChromePalette.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

namespace {

PopupMenu sectionMenu(const NodePalette::Section& section) {
    PopupMenu menu;
    menu.setLookAndFeel(&WorkspaceDock::menuLookAndFeel());
    for (int i = 0; i < section.entryCount; ++i) {
        const auto& item = section.entries[i];
        Image icon(Image::ARGB, 32, 32, true);
        Graphics graphics(icon);
        NodePaletteEntryIconRenderer::paint(graphics, item.kind, icon.getBounds().toFloat(), false);
        menu.addItem((int) item.kind + 1, String::fromUTF8(item.label), true, false, icon);
    }
    return menu;
}

class HistoryButton final : public Button {
public:
    explicit HistoryButton(bool forward) : Button(forward ? "Redo" : "Undo") {
        setComponentID(forward ? "history.redo" : "history.undo");
        setTooltip(getName());
        setMouseClickGrabsKeyboardFocus(false);
        setMouseCursor(MouseCursor::PointingHandCursor);
        arrow.startNewSubPath(8.f, 4.f);
        arrow.lineTo(3.f, 9.f);
        arrow.lineTo(8.f, 14.f);
        arrow.startNewSubPath(3.f, 9.f);
        arrow.lineTo(13.f, 9.f);
        arrow.quadraticTo(21.f, 9.f, 21.f, 19.f);
        if (forward) {
            arrow.applyTransform(AffineTransform::scale(-1.f, 1.f, 12.f, 12.f));
        }
    }

    void paintButton(Graphics& graphics, bool hovered, bool down) override {
        const auto bounds = getLocalBounds().toFloat();
        if (isEnabled() && (hovered || down || hasKeyboardFocus(false))) {
            graphics.setColour(CanvasChromePalette::raisedSurface);
            graphics.fillRoundedRectangle(bounds.reduced(1.f, 4.f), 4.f);
        }
        graphics.setColour(!isEnabled() ? CanvasChromePalette::strongBorder.withAlpha(0.36f)
                : down || hasKeyboardFocus(false) ? CanvasChromePalette::focus : CanvasChromePalette::text);
        graphics.strokePath(arrow, PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded),
                AffineTransform::translation(bounds.getCentreX() - 12.f, bounds.getCentreY() - 12.f));
    }

private:
    Path arrow;
};

class NodeMenuBar final : public MenuBarComponent, private MenuBarModel, public TooltipClient {
public:
    explicit NodeMenuBar(const NodePalette& catalogue) : style(catalogue) {
        setOpaque(true);
        setMouseCursor(MouseCursor::PointingHandCursor);
        setLookAndFeel(&style);
        setModel(this);
    }

    ~NodeMenuBar() override {
        setModel(nullptr);
        setLookAndFeel(nullptr);
    }

    String getTooltip() override {
        return style.palette.hoverTextAt(getMouseXYRelative().toFloat() + getPosition().toFloat());
    }

    std::function<void(std::optional<NodeKind>)> onPlacement;

private:
    struct Style final : LookAndFeel_V4 {
        explicit Style(const NodePalette& catalogue) : palette(catalogue) {}

        int getMenuBarItemWidth(MenuBarComponent&, int index, const String&) override {
            return palette.groupBounds(index).toNearestInt().getWidth();
        }

        void drawMenuBarBackground(Graphics& graphics, int width, int height, bool, MenuBarComponent&) override {
            graphics.fillAll(CanvasChromePalette::dockSurface);
            graphics.setColour(CanvasChromePalette::border);
            graphics.drawHorizontalLine(height - 1, 0.f, (float) width);
        }

        void drawMenuBarItem(Graphics& graphics, int width, int height, int, const String& title,
                bool hovered, bool open, bool, MenuBarComponent&) override {
            const auto item = Rectangle<float>((float) width, (float) height).reduced(0.f, 4.f);
            if (hovered || open) {
                graphics.setColour(CanvasChromePalette::raisedSurface);
                graphics.fillRoundedRectangle(item, 4.f);
            }
            const float fontHeight = jlimit(14.f, 17.f, palette.menuBounds().getWidth() / 26.f);
            graphics.setFont(Amaranth::headingFont(fontHeight));
            graphics.setColour(CanvasChromePalette::text);
            graphics.drawText(title, item.withTrimmedRight(12.f), Justification::centred);
            const auto centre = item.getCentre().translated(
                    GlyphArrangement::getStringWidth(graphics.getCurrentFont(), title) * 0.5f + 3.f, 0.f);
            Path arrow;
            arrow.startNewSubPath(centre.translated(-3.f, -1.f));
            arrow.lineTo(centre.translated(0.f, 2.f));
            arrow.lineTo(centre.translated(3.f, -1.f));
            graphics.setColour(CanvasChromePalette::mutedText);
            graphics.strokePath(arrow, PathStrokeType(1.25f));
        }

        const NodePalette& palette;
    };

    StringArray getMenuBarNames() override {
        StringArray names;
        for (int i = 0; i < style.palette.sectionCount(); ++i) {
            names.add(style.palette.section(i).title);
        }
        return names;
    }

    PopupMenu getMenuForIndex(int index, const String&) override {
        return sectionMenu(style.palette.section(index));
    }

    void menuBarActivated(bool active) override {
        if (active) {
            onPlacement(std::nullopt);
        }
    }

    void menuItemSelected(int item, int) override {
        onPlacement((NodeKind) (item - 1));
    }

    Style style;
};

}

void NodeCanvas::updateHistoryButtons() {
    undoButton->setEnabled(document.canUndo());
    redoButton->setEnabled(document.canRedo());
}

void NodeCanvas::createNodeMenuBar() {
    undoButton = std::make_unique<HistoryButton>(false);
    redoButton = std::make_unique<HistoryButton>(true);
    undoButton->onClick = [this] { undo(); };
    redoButton->onClick = [this] { redo(); };
    updateHistoryButtons();
    addAndMakeVisible(*undoButton);
    addAndMakeVisible(*redoButton);
    auto bar = std::make_unique<NodeMenuBar>(palette);
    bar->onPlacement = [this](std::optional<NodeKind> kind) {
        if (pendingNodeKind == kind) {
            return;
        }
        pendingNodeKind = kind;
        if (kind) {
            grabKeyboardFocus();
            setMouseCursor(MouseCursor::CrosshairCursor);
            editStatusMessage = "Click to place " + labelForNodeKind(*kind) + ". Esc to cancel.";
        } else {
            setMouseCursor(MouseCursor::NormalCursor);
            editStatusMessage.clear();
        }
        requestCanvasStatusRepaint();
    };
    addAndMakeVisible(*bar);
    nodeMenuBar = std::move(bar);
}

void NodeCanvas::showNodeCreationMenu(Point<float> canvasPosition) {
    PopupMenu menu;
    menu.setLookAndFeel(&WorkspaceDock::menuLookAndFeel());
    for (int index = 0; index < palette.sectionCount(); ++index) {
        const auto& section = palette.section(index);
        menu.addSubMenu(section.title, sectionMenu(section));
    }
    const auto worldPosition = viewport.toWorld(canvasPosition);
    const auto target = Rectangle<int>(1, 1).withPosition(canvasPosition.roundToInt());
    const SafePointer<NodeCanvas> safe(this);
    const auto options = PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(localAreaToGlobal(target)).withDeletionCheck(*this);
    lastPopupMenuTargetScreenArea = options.getTargetScreenArea();
    menu.showMenuAsync(options, [safe, worldPosition](int result) {
        if (safe != nullptr && result > 0) {
            safe->applyAuthoringResult(safe->authoring.addNode((NodeKind) (result - 1), worldPosition));
        }
    });
}

void NodeCanvas::showGuideMenu(const String& id, Point<float> position) {
    const SafePointer<NodeCanvas> safe(this);
    PopupMenu menu;
    menu.setLookAndFeel(&WorkspaceDock::menuLookAndFeel());
    menu.addItem("Edit curve", [safe, id] {
        if (safe != nullptr) {
            safe->openGuideEditor(id);
        }
    });
    menu.addItem("Duplicate", [safe, id] {
        if (safe == nullptr) {
            return;
        }
        const auto result = safe->commands.duplicateGuideCurve(id);
        if (result.succeeded()) {
            auto& state = safe->guideShelfState;
            state.selectedGuideId = result.nodeId;
            state.hoveredGuideId.clear();
            state.offset = WorkspaceDock::guideStrip(safe->workspaceDockLayout().workspace,
                    (int) safe->graph.getGuideCurves().size()).maximumOffset;
            safe->dockInteraction->setFocus({ WorkspaceDockFocusTarget::GuideTile, result.nodeId });
            safe->notifyGraphDocumentStateChanged();
            safe->requestCanvasRepaint();
        }
    });
    menu.addItem("Delete curve", [safe, id] {
        if (safe != nullptr) {
            safe->requestDeleteGuideCurve(id);
        }
    });
    const auto point = localPointToGlobal(position.roundToInt());
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea({ point.x, point.y, 1, 1 }).withDeletionCheck(*this));
}

}
