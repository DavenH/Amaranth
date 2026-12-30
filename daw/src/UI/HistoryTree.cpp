#include <algorithm>

#include "UI/EditHistory.h"

namespace Daw {

using namespace juce;

EditHistory::TreeView::TreeView(EditHistory& history) : owner(history) {
    setName("History branches");
    startTimer(10000);
}

void EditHistory::TreeView::timerCallback() {
    owner.repaint(0, 0, owner.getWidth(), header);
    owner.repaint(owner.axis.bounds);
}

void EditHistory::TreeView::moved() {
    setHover(-1);
    owner.positionActions();
    owner.repaint(owner.viewport.getBounds().withLeft(0));
}

int EditHistory::TreeView::hit(Position at) const {
    const auto& columns = owner.visible;
    const auto it = std::lower_bound(columns.begin(), columns.end(), at.x - 16,
            [&](int i, int x) { return owner.nodes[i].at.x + owner.nodes[i].extra < x; });
    if (it == columns.end()) {
        return -1;
    }
    const auto delta = at - owner.nodes[*it].at;
    return delta.x >= -16 && std::abs(delta.y) <= 15 ? *it : -1;
}

void EditHistory::TreeView::mouseMove(const MouseEvent& event) {
    setHover(hit(event.getPosition()));
}

void EditHistory::TreeView::setHover(int index) {
    if (index == hover) {
        return;
    }
    hover = index;
    setMouseCursor(index < 0 ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor);
    owner.repaint(0, header, owner.getWidth(), owner.getHeight() - header);
}

String EditHistory::TreeView::getTooltip() {
    if (hover < 0) {
        return {};
    }
    const auto& point = owner.model.points[hover];
    if (owner.nodes[hover].extra) {
        if (!owner.nodes[hover].collapsed && owner.pinnedInside(point.run)) {
            return "Unpin Before to collapse";
        }
        return owner.nodes[hover].collapsed ? "Expand " + String(point.run.getLength()) + " edits"
                                            : String("Click count to collapse");
    }
    auto label = point.named ? "Version " + point.label : point.label;
    if (point.retainedLabel.isNotEmpty()) {
        label += " (" + point.retainedLabel + ")";
    }
    const auto age = HistoryTimeline::age(point.created, Time::getCurrentTime());
    return label + " in " + point.branch + (age.isEmpty() ? String() : "\t" + age);
}

void EditHistory::TreeView::mouseExit(const MouseEvent&) {
    setHover(-1);
}

void EditHistory::TreeView::mouseDown(const MouseEvent& event) {
    const int index = hit(event.getPosition());
    acquired = index >= 0;
    dragged = false;
    if (acquired && !event.mods.isShiftDown()) {
        const auto& node = owner.nodes[index];
        if (node.extra && !node.collapsed && event.x > node.at.x + 15) {
            acquired = false;
            owner.toggleRun(index);
            return;
        }
    }
    draggingA = event.mods.isShiftDown() || (index == owner.before.index && index != owner.after.index);
    if (!draggingA || event.mods.isShiftDown() || owner.pin.getToggleState()) {
        owner.choose(index, draggingA, false);
    }
}

void EditHistory::TreeView::mouseDrag(const MouseEvent& event) {
    if (acquired) {
        const auto at = event.getPosition();
        const auto local = owner.viewport.getLocalPoint(this, at);
        owner.viewport.autoScroll(local.x, local.y, 18, 18);
        const int index = hit(at);
        setHover(index);
        if (index != (draggingA ? owner.before.index : owner.after.index)) {
            dragged = true;
            owner.choose(index, draggingA, false);
        }
    }
}

void EditHistory::TreeView::mouseUp(const MouseEvent& event) {
    if (acquired) {
        acquired = false;
        const int index = hit(event.getPosition());
        if (!dragged && draggingA && !owner.pin.getToggleState()) {
            owner.choose(index, false, false);
        }
        if (!dragged && index >= 0 && !event.mods.isShiftDown() && owner.nodes[index].collapsed) {
            owner.toggleRun(index);
        }
        owner.listen(false);
    }
}

void EditHistory::TreeView::drawEdge(Graphics& g, int index) {
    const auto& node = owner.nodes[index];
    if (node.parent < 0 || owner.nodes[node.parent].at.x > g.getClipBounds().getRight()) {
        return;
    }
    const auto& palette = owner.palette;
    const auto& parent = owner.nodes[node.parent];
    const auto start = parent.at.translated(parent.extra, 0).toFloat();
    const auto end = node.at.toFloat();
    const bool selected = node.path == 1 || node.path == 2;
    g.setColour(node.path == 1 ? palette.periwinkle : node.path == 2 ? palette.master : palette.strongBorder);
    Path line;
    line.startNewSubPath(start);
    const float bend = jmin(86.f, end.x - start.x);
    line.cubicTo(start.x + bend * .55f, start.y, start.x + bend * .45f, end.y, start.x + bend, end.y);
    line.lineTo(end);
    const PathStrokeType stroke(selected ? 2.7f : 1.7f);
    if (owner.model.points[index].retainedLabel.isNotEmpty()) {
        Path dashed;
        const float lengths[] { 4.f, 4.f };
        stroke.createDashedStroke(dashed, line, lengths, 2);
        g.fillPath(dashed);
    } else {
        g.strokePath(line, stroke);
    }
}

void EditHistory::TreeView::drawCount(Graphics& g, int index) {
    const auto& node = owner.nodes[index];
    const auto& palette = owner.palette;
    const auto& point = owner.model.points[index];
    auto area = Rectangle<int>(node.at.x + 16, node.at.y - 9, node.extra, 18);
    const auto ink = hover == index ? palette.master : palette.text;
    g.setColour(owner.laneColour(point.lane));
    g.fillRect(area);
    g.setColour(ink.withAlpha(hover == index ? .18f : .09f));
    g.fillRoundedRectangle(area.toFloat(), 4.f);
    g.setColour(ink);
    const auto centre = area.removeFromLeft(12).getCentre().toFloat();
    Path arrow;
    arrow.addTriangle(-2.f, -3.5f, 2.5f, 0.f, -2.f, 3.5f);
    g.fillPath(arrow, AffineTransform::rotation(node.collapsed ? 0.f : MathConstants<float>::halfPi)
            .translated(centre.x, centre.y));
    g.setFont(FontOptions(13.f, Font::bold));
    g.drawText(String(point.run.getLength()), area.withTrimmedRight(3), Justification::centred);
}

void EditHistory::TreeView::drawPoint(Graphics& g, int index) {
    const auto& point = owner.model.points[index];
    const auto& palette = owner.palette;
    const auto& node = owner.nodes[index];
    if (node.extra) {
        drawCount(g, index);
    }
    const bool before = index == owner.before.index;
    const bool after = index == owner.after.index;
    const auto box = Rectangle<float>(20.f, 20.f).withCentre(node.at.toFloat());
    const auto colour = node.path == 1 ? palette.periwinkle : node.path == 2 ? palette.master
            : point.named ? palette.text : palette.mutedText;
    const bool selected = before || after;
    g.setColour(owner.laneColour(point.lane));
    const auto backdrop = point.icon ? box : box.reduced(point.revision || point.end ? 2.f : 4.f);
    g.fillEllipse(selected ? box.expanded(3.f) : backdrop);
    if (index == hover || index == owner.model.current) {
        g.setColour(index == hover ? palette.master : palette.copper);
        if (selected && point.icon) {
            g.drawRoundedRectangle(box.expanded(5.f, 2.f), 5.f, 1.5f);
        } else {
            g.drawEllipse(box.expanded(3.f), 1.5f);
        }
    }
    if (selected) {
        paintComparisonMark(g, palette, node.at, before && after ? 1 : before ? 0 : 2, point.icon ? 26 : 18);
    }
    if (point.icon) {
        g.setColour(after ? palette.inkOn(palette.master) : before ? palette.periwinkle
                : index == hover ? palette.master : colour);
        paintIcon(g, *point.icon, node.at.toFloat(), 16.f);
        return;
    }
    if (selected) {
        return;
    }
    g.setColour(colour);
    if (point.named) {
        Path diamond;
        diamond.addPolygon(box.getCentre(), 4, 8.f);
        g.fillPath(diamond);
    } else if (point.revision || point.fork || point.dayCheckpoint) {
        g.drawEllipse(box.reduced(4.f), 2.f);
    } else {
        g.fillEllipse(box.reduced(point.end ? 4.f : 6.f));
    }
}

void EditHistory::TreeView::paint(Graphics& g) {
    const auto clip = g.getClipBounds().expanded(18, 18);
    // The first point past the right edge may still have an incoming line in view.
    for (const auto& lane : owner.rows) {
        auto it = std::lower_bound(lane.begin(), lane.end(), clip.getX(),
                [&](int i, int x) { return owner.nodes[i].at.x + owner.nodes[i].extra < x; });
        for (; it != lane.end(); ++it) {
            drawEdge(g, *it);
            if (owner.nodes[*it].at.x > clip.getRight()) {
                break;
            }
        }
    }
    auto it = std::lower_bound(owner.visible.begin(), owner.visible.end(), clip.getX(),
            [&](int i, int x) { return owner.nodes[i].at.x + owner.nodes[i].extra < x; });
    for (; it != owner.visible.end() && owner.nodes[*it].at.x <= clip.getRight(); ++it) {
        if (isPositiveAndBelow(owner.nodes[*it].at.y - clip.getY(), clip.getHeight())) {
            drawPoint(g, *it);
        }
    }
}

}
