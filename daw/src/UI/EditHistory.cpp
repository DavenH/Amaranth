#include <algorithm>

#include "UI/EditHistory.h"

namespace Daw {

using namespace juce;

EditHistory::EditHistory(const Theme& theme, HistoryTimeline timeline, Reader reader, Selection onSelect) :
        palette(theme)
    ,   model(std::move(timeline))
    ,   read(std::move(reader))
    ,   selected(std::move(onSelect))
    ,   nodes(model.points.size())
    ,   rows(model.lanes) {
    setName("Edit history");
    addAndMakeVisible(viewport);
    viewport.setComponentID("branches");
    viewport.setViewedComponent(&tree, false);
    viewport.setScrollBarThickness(9);
    lookAndFeelChanged();
    viewport.setScrollOnDragEnabled(false);
    viewport.setWantsKeyboardFocus(false);
    configureControls();
    const int prior = model.points[model.current].before;
    before.index = prior < 0 ? model.current : prior;
    after.index = model.current;
    filter(false);
}

void EditHistory::configureControls() {
    for (auto* button : { &all, &saved, &pin, &previous, &next }) {
        addAndMakeVisible(button);
        button->setWantsKeyboardFocus(false);
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    all.setConnectedEdges(Button::ConnectedOnRight);
    saved.setConnectedEdges(Button::ConnectedOnLeft);
    all.onClick = [this] { filter(false); };
    saved.onClick = [this] { filter(true); };
    pin.setToggleState(true, dontSendNotification);
    pin.onClick = [this] {
        pin.setToggleState(!pin.getToggleState(), dontSendNotification);
        choose(after.index, false, true);
    };
    previous.onClick = [this] { choose(neighbour(after.index, -1), false, true); };
    next.onClick = [this] { choose(neighbour(after.index, 1), false, true); };
    previous.setTooltip("Previous edit\tLeft");
    next.setTooltip("Next edit\tRight");
}

void EditHistory::lookAndFeelChanged() {
    for (auto* bar : { &viewport.getHorizontalScrollBar(), &viewport.getVerticalScrollBar() }) {
        bar->setColour(ScrollBar::thumbColourId, palette.strongBorder);
    }
}

int EditHistory::preferredHeight() const {
    return header + jlimit(86, 210, model.lanes * 54 + 20);
}

void EditHistory::resized() {
    auto area = getLocalBounds();
    auto bar = area.removeFromTop(header).reduced(12, 5);
    saved.setBounds(bar.removeFromRight(100));
    all.setBounds(bar.removeFromRight(72));
    bar.removeFromLeft(108);
    pin.setBounds(bar.removeFromLeft(64));
    bar.removeFromLeft(8);
    previous.setBounds(bar.removeFromLeft(28));
    next.setBounds(bar.removeFromLeft(28));
    viewport.setBounds(area);
    layoutTree();
    reveal(after.index);
}

void EditHistory::filter(bool checkpoints) {
    saved.setToggleState(checkpoints, dontSendNotification);
    all.setToggleState(!checkpoints, dontSendNotification);
    visible.clear();
    for (auto& row : rows) {
        row.clear();
    }
    for (int i = 0; i < (int) nodes.size(); ++i) {
        auto& node = nodes[i];
        const auto& point = model.points[i];
        node.parent = point.parent;
        if (node.parent >= 0 && nodes[node.parent].column < 0) {
            node.parent = nodes[node.parent].parent;
        }
        node.column = -1;
        if (!checkpoints || point.revision || point.dayCheckpoint || point.end || i == model.current || i == before.index
                || i == after.index || point.parent < 0) {
            node.column = (int) visible.size();
            visible.push_back(i);
            const int lane = point.lane;
            const int offset = lane % 2 ? -(lane + 1) / 2 : lane / 2;
            rows[model.lanes / 2 + offset].push_back(i);
        }
    }
    layoutTree();
    choose(after.index, false, true);
}

void EditHistory::layoutTree() {
    if (viewport.getLocalBounds().isEmpty()) {
        return;
    }
    const int minimum = 186 + 34 * ((int) visible.size() - 1);
    const int scrollbar = viewport.getScrollBarThickness();
    const int minimumHeight = model.lanes * 44 + 16;
    const bool vertical = minimumHeight > viewport.getHeight() - (minimum > viewport.getWidth() ? scrollbar : 0);
    const int content = jmax(minimum, viewport.getWidth() - (vertical ? scrollbar : 0));
    const bool horizontal = content + (vertical ? scrollbar : 0) > viewport.getWidth();
    const int height = jmax(minimumHeight, viewport.getHeight() - (horizontal ? scrollbar : 0));
    viewport.setScrollBarsShown(vertical, horizontal);
    tree.setSize(content, height);
    const float spacing = (float) (content - 186) / jmax(1, (int) visible.size() - 1);
    const float row = (float) (height - 16) / model.lanes;
    for (int r = 0; r < model.lanes; ++r) {
        const int y = 16 + roundToInt((r + .5f) * row);
        for (int i : rows[r]) {
            nodes[i].at = { 40 + roundToInt(nodes[i].column * spacing), y };
        }
    }
    tree.repaint();
}

void EditHistory::reveal(int index) {
    const auto at = nodes[index].at;
    const auto bounds = viewport.getViewArea();
    if (bounds.getWidth() < 186 || bounds.getHeight() < 50) {
        return;
    }
    const int x = jlimit(at.x + 146 - bounds.getWidth(), at.x - 40, bounds.getX());
    const int y = jlimit(at.y + 18 - bounds.getHeight(), at.y - 32, bounds.getY());
    viewport.setViewPosition(x, y);
}

String EditHistory::description(int index) const {
    const auto& point = model.points[index];
    const auto label = point.abandoned ? "Earlier take" : point.label;
    return label + "   " + point.time;
}

void EditHistory::paint(Graphics& g) {
    g.fillAll(palette.canvasBackground);
    auto bar = getLocalBounds().removeFromTop(header).reduced(12, 0);
    g.setColour(palette.surface);
    g.fillRect(getLocalBounds().removeFromTop(header));
    g.setColour(palette.text);
    g.setFont(FontOptions(15.f, Font::bold));
    g.drawText("Edit history", bar.removeFromLeft(108), Justification::centredLeft);
    bar.setLeft(next.getRight() + 18);
    bar.setRight(all.getX() - 12);
    g.setFont(FontOptions(14.f));
    g.setColour(palette.periwinkle);
    g.drawText("A    " + description(before.index), bar.removeFromLeft(bar.getWidth() / 2), Justification::centredLeft);
    g.setColour(palette.master);
    g.drawText("B    " + description(after.index), bar, Justification::centredLeft);
}

int EditHistory::neighbour(int index, int direction) const {
    const int column = nodes[index].column + direction;
    return isPositiveAndBelow(column, (int) visible.size()) ? visible[column] : -1;
}

int EditHistory::adjacentLane(int index, int direction) const {
    const auto at = nodes[index].at;
    const auto row = std::find_if(rows.begin(), rows.end(), [&](const auto& lane) {
        return !lane.empty() && nodes[lane.front()].at.y == at.y;
    });
    const int target = (int) (row - rows.begin()) + direction;
    if (!isPositiveAndBelow(target, model.lanes) || rows[target].empty()) {
        return -1;
    }
    const auto& lane = rows[target];
    const auto right = std::lower_bound(lane.begin(), lane.end(), index);
    if (right == lane.end()) {
        return lane.back();
    }
    if (right == lane.begin() || nodes[*right].at.x - at.x < at.x - nodes[right[-1]].at.x) {
        return *right;
    }
    return right[-1];
}

bool EditHistory::keyPressed(const KeyPress& key) {
    const auto code = key.getKeyCode();
    const bool first = key.getModifiers().isShiftDown();
    const int index = first ? before.index : after.index;
    if (code == KeyPress::leftKey || code == KeyPress::rightKey) {
        choose(neighbour(index, code == KeyPress::leftKey ? -1 : 1), first, true);
    } else if (code == KeyPress::upKey || code == KeyPress::downKey) {
        choose(adjacentLane(index, code == KeyPress::upKey ? -1 : 1), first, true);
    } else {
        return false;
    }
    return true;
}

void EditHistory::choose(int index, bool first, bool scroll) {
    if (index < 0) {
        return;
    }
    if (first) {
        pin.setToggleState(true, dontSendNotification);
    }
    const bool pinned = pin.getToggleState();
    const int b = first ? after.index : index;
    const int prior = saved.getToggleState() ? nodes[b].parent : model.points[b].before;
    const int a = pinned ? (first ? index : before.index) : (prior < 0 ? b : prior);
    pin.setButtonText(pinned ? "Unpin" : "Pin A");
    pin.setTooltip(pinned ? "Follow previous edit" : "Keep A fixed");
    previous.setEnabled(neighbour(b, -1) >= 0);
    next.setEnabled(neighbour(b, 1) >= 0);
    compare(a, b);
    highlight();
    if (scroll) {
        reveal(index);
    }
    repaint();
}

void EditHistory::load(Endpoint& endpoint, int index) {
    if (endpoint.index != index || !endpoint.score.isObject()) {
        endpoint = { index, read(model.points[index].request()) };
    }
}

void EditHistory::compare(int a, int b) {
    if (before.index == a && after.index == b && before.score.isObject() && after.score.isObject()) {
        return;
    }
    if (before.index != a && (after.index == a || before.index == b)) {
        std::swap(before, after);
    }
    load(before, a);
    if (a == b) {
        after = before;
    } else {
        load(after, b);
    }
    selected(before.score, after.score);
}

void EditHistory::highlight() {
    for (int i : highlighted) {
        nodes[i].path = 0;
    }
    highlighted.clear();
    int a = before.index;
    int b = after.index;
    // Parents precede their children. Stop at the common ancestor.
    while (a != b) {
        int& child = a > b ? a : b;
        nodes[child].path = a > b ? 1 : 2;
        highlighted.push_back(child);
        child = nodes[child].parent;
    }
    tree.repaint();
}

EditHistory::TreeView::TreeView(EditHistory& history) : owner(history) {
    setName("History branches");
}

int EditHistory::TreeView::hit(Position at) const {
    const auto& columns = owner.visible;
    auto it = std::lower_bound(columns.begin(), columns.end(), at.x - 142,
            [&](int i, int x) { return owner.nodes[i].at.x < x; });
    for (; it != columns.end(); ++it) {
        const int i = *it;
        const auto delta = at - owner.nodes[i].at;
        if (delta.x < -38) {
            break;
        }
        if (owner.model.points[i].named && labelBounds(i).contains(at)) {
            return i;
        }
        if (delta.x >= -16 && std::abs(delta.y) <= 15 && (delta.x <= 16 || owner.model.points[i].end)) {
            return i;
        }
    }
    return -1;
}

void EditHistory::TreeView::mouseMove(const MouseEvent& event) {
    const int index = hit(event.getPosition());
    if (index == hover) {
        return;
    }
    hover = index;
    setMouseCursor(index < 0 ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor);
    if (index < 0) {
        setTooltip({});
    } else {
        const auto& point = owner.model.points[index];
        setTooltip(point.end && !point.abandoned ? point.branch : point.label + "    " + point.time);
    }
    repaint();
}

void EditHistory::TreeView::mouseExit(const MouseEvent&) {
    hover = -1;
    setTooltip({});
    repaint();
}

void EditHistory::TreeView::mouseDown(const MouseEvent& event) {
    const int index = hit(event.getPosition());
    acquired = index >= 0;
    draggingA = event.mods.isShiftDown() || (index == owner.before.index && index != owner.after.index);
    owner.choose(index, draggingA, false);
}

void EditHistory::TreeView::mouseDrag(const MouseEvent& event) {
    if (acquired) {
        const auto at = event.getPosition();
        const auto local = owner.viewport.getLocalPoint(this, at);
        owner.viewport.autoScroll(local.x, local.y, 18, 18);
        const int index = hit(at);
        if (index != (draggingA ? owner.before.index : owner.after.index)) {
            owner.choose(index, draggingA, false);
        }
    }
}

void EditHistory::TreeView::drawEdge(Graphics& g, int index) {
    const auto& node = owner.nodes[index];
    if (node.parent < 0 || owner.nodes[node.parent].at.x > g.getClipBounds().getRight()) {
        return;
    }
    const auto& palette = owner.palette;
    const auto start = owner.nodes[node.parent].at.toFloat();
    const auto end = node.at.toFloat();
    const bool selected = node.path == 1 || node.path == 2;
    g.setColour(node.path == 1 ? palette.periwinkle : node.path == 2 ? palette.master : palette.strongBorder);
    Path line;
    line.startNewSubPath(start);
    const float bend = jmin(86.f, end.x - start.x);
    line.cubicTo(start.x + bend * .55f, start.y, start.x + bend * .45f, end.y, start.x + bend, end.y);
    line.lineTo(end);
    const PathStrokeType stroke(selected ? 2.7f : 1.7f);
    if (owner.model.points[index].abandoned) {
        Path dashed;
        const float lengths[] { 4.f, 4.f };
        stroke.createDashedStroke(dashed, line, lengths, 2);
        g.fillPath(dashed);
    } else {
        g.strokePath(line, stroke);
    }
}

void EditHistory::TreeView::drawPoint(Graphics& g, int index) {
    const auto& point = owner.model.points[index];
    const auto& palette = owner.palette;
    const auto& node = owner.nodes[index];
    const bool a = index == owner.before.index;
    const bool b = index == owner.after.index;
    const auto box = Rectangle<float>(20.f, 20.f).withCentre(node.at.toFloat());
    const auto colour = a || node.path == 1 ? palette.periwinkle : b || node.path == 2 ? palette.master
            : point.named ? palette.text : palette.mutedText;
    if (index == hover) {
        g.setColour(palette.text);
        g.drawEllipse(box.expanded(4.f), 1.3f);
    }
    g.setColour(palette.canvasBackground);
    g.fillEllipse(a || b ? box.expanded(2.f) : box.reduced(point.revision || point.end ? 2.f : 4.f));
    g.setColour(colour);
    if (a || b) {
        if (a) {
            g.drawRoundedRectangle(box, 3.f, 2.f);
        }
        if (b) {
            g.setColour(palette.master);
            g.fillEllipse(a ? box.reduced(2.f) : box);
            g.setColour(palette.inkOn(palette.master));
        }
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText(b ? "B" : "A", box, Justification::centred);
    } else if (point.named) {
        Path diamond;
        diamond.addPolygon(box.getCentre(), 4, 8.f);
        g.fillPath(diamond);
    } else if (point.revision || point.dayCheckpoint) {
        g.drawEllipse(box.reduced(4.f), 2.f);
    } else {
        g.fillEllipse(box.reduced(point.end ? 4.f : 6.f));
    }
}

Rectangle<int> EditHistory::TreeView::labelBounds(int index) const {
    const auto& node = owner.nodes[index];
    const auto& point = owner.model.points[index];
    const auto at = node.at;
    const auto& columns = owner.visible;
    int width = 76;
    for (int col = jmax(0, node.column - 2); col < jmin((int) columns.size(), node.column + 3); ++col) {
        const int other = columns[col];
        if (other != index && owner.model.points[other].named && owner.model.points[other].lane == point.lane) {
            width = jmin(width, std::abs(owner.nodes[other].at.x - at.x) - 4);
        }
    }
    return { at.x - width / 2, at.y - 29, width, 16 };
}

void EditHistory::TreeView::drawLabel(Graphics& g, int index) {
    const auto& point = owner.model.points[index];
    const auto& node = owner.nodes[index];
    const auto& palette = owner.palette;
    const auto at = node.at;
    if (point.named) {
        g.setFont(FontOptions(13.f, Font::bold));
        g.setColour(palette.text);
        g.drawText(point.label, labelBounds(index), Justification::centred);
    }
    if (point.end) {
        const bool current = point.lane == 0;
        g.setColour(point.abandoned ? palette.mutedText : palette.text);
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText(point.abandoned ? "Earlier take" : point.branch, at.x + 23, at.y - 10, 116, 20, Justification::centredLeft);
        if (current) {
            g.setColour(palette.copper);
            g.fillEllipse((float) at.x + 14.f, (float) at.y - 3.f, 6.f, 6.f);
        }
    }
}

void EditHistory::TreeView::paint(Graphics& g) {
    const auto clip = g.getClipBounds().expanded(146, 30);
    // The first point past the right edge may still have an incoming line in view.
    for (const auto& lane : owner.rows) {
        auto it = std::lower_bound(lane.begin(), lane.end(), clip.getX(),
                [&](int i, int x) { return owner.nodes[i].at.x < x; });
        for (; it != lane.end(); ++it) {
            drawEdge(g, *it);
            if (owner.nodes[*it].at.x > clip.getRight()) {
                break;
            }
        }
    }
    auto it = std::lower_bound(owner.visible.begin(), owner.visible.end(), clip.getX(),
            [&](int i, int x) { return owner.nodes[i].at.x < x; });
    for (; it != owner.visible.end() && owner.nodes[*it].at.x <= clip.getRight(); ++it) {
        if (clip.contains(owner.nodes[*it].at)) {
            drawPoint(g, *it);
            drawLabel(g, *it);
        }
    }
}

}
