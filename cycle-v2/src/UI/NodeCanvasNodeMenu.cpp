#include "UI/NodeCanvas.h"
#include "UI/NodePaletteEntryIconRenderer.h"

namespace CycleV2 {

void NodeCanvas::showNodeCreationMenu(Point<float> canvasPosition, int category) {
    PopupMenu menu;
    std::vector<NodeKind> kinds;
    for (int index = 0; index < palette.sectionCount(); ++index) {
        if (category >= 0 && category != index) {
            continue;
        }
        const auto& section = palette.section(index);
        PopupMenu entries;
        for (int entry = 0; entry < section.entryCount; ++entry) {
            const auto& item = section.entries[entry];
            kinds.push_back(item.kind);
            Image icon(Image::ARGB, 32, 32, true);
            Graphics graphics(icon);
            NodePaletteEntryIconRenderer::paint(graphics, item.kind, icon.getBounds().toFloat(), false);
            entries.addItem((int) kinds.size(), String::fromUTF8(item.label), true, false, icon);
        }
        if (category >= 0) {
            menu = std::move(entries);
        } else {
            menu.addSubMenu(section.title, entries);
        }
    }
    const Point<float> worldPosition = viewport.toWorld(canvasPosition);
    const auto target = category >= 0 ? palette.groupBounds(category).toNearestInt()
            : Rectangle<int>(1, 1).withPosition(canvasPosition.roundToInt());
    const Component::SafePointer<NodeCanvas> safe(this);
    const auto options = PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(localAreaToGlobal(target)).withDeletionCheck(*this);
    lastPopupMenuTargetScreenArea = options.getTargetScreenArea();
    menu.showMenuAsync(options,
            [safe, worldPosition, category, kinds = std::move(kinds)](int result) {
                if (safe != nullptr && result > 0 && result <= (int) kinds.size()) {
                    const auto kind = kinds[(size_t) result - 1];
                    if (category >= 0) {
                        safe->pendingNodeKind = kind;
                        safe->grabKeyboardFocus();
                        safe->updateHoverAt(safe->getMouseXYRelative().toFloat(), ModifierKeys::getCurrentModifiers());
                    } else {
                        safe->applyAuthoringResult(safe->authoring.addNode(kind, worldPosition));
                    }
                    safe->requestCanvasRepaint();
                }
            });
}

void NodeCanvas::showGuideMenu(const String& id, Point<float> position) {
    const SafePointer<NodeCanvas> safe(this);
    PopupMenu menu;
    menu.addItem("Edit curve", [safe, id] {
        if (safe != nullptr) {
            safe->openGuideEditor(id);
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
