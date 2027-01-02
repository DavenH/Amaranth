#include <algorithm>

#include "UI/EditHistory.h"

namespace Daw {

using namespace juce;

EditHistory::Action::Action(const Theme& theme, String name, Icon symbol) :
        TextButton(name)
    ,   palette(theme)
    ,   icon(symbol) {
}

void EditHistory::Action::describe(const String& name, const String& text) {
    setButtonText(name);
    setTitle(name + " " + text);
    detail = text;
    repaint();
}

namespace {

struct Columns {
    Columns(Rectangle<int> area, int rails) {
        area.removeFromRight(12);
        age = area.removeFromRight(76);
        change = area.removeFromRight(jlimit(103, 124, area.getWidth() / 4)).withTrimmedRight(4);
        area.removeFromLeft(rails);
        icon = area.removeFromLeft(area.getWidth() >= 310 ? 22 : 0);
        edit = area.removeFromLeft(area.getWidth() / 2).withTrimmedRight(6);
        subject = area.withTrimmedRight(6);
    }

    Rectangle<int> icon, edit, subject, change, age;
};

String caption(const HistoryTimeline::Point& point, bool collapsed) {
    if (collapsed && point.mixedRun) {
        return "Edit notes";
    }
    if (collapsed && point.property == "gain") {
        return "Set gain";
    }
    return point.caption();
}

bool clipped(const String& text, int width) {
    return GlyphArrangement::getStringWidthInt(Font(FontOptions(14.f)), text) > width;
}

}

EditHistory::Filter::Filter(const Theme& theme, const String& label) : TextButton(label), palette(theme) {}

void EditHistory::Filter::paintButton(Graphics& g, bool over, bool down) {
    if (getToggleState() || over || down) {
        g.setColour(getToggleState() ? palette.areaSelection : palette.rulerSurface);
        g.fillRoundedRectangle(getLocalBounds().reduced(2).toFloat(), getHeight() * .5f - 2.f);
    }
    g.setColour(getToggleState() ? palette.text : palette.mutedText);
    g.setFont(Theme::boldFont(14.f));
    g.drawText(getButtonText(), getLocalBounds(), Justification::centred);
}

String EditHistory::Action::getTooltip() {
    if (icon == Icon::History || !isEnabled()) {
        return {};
    }
    if (icon == Icon::Headphones) {
        return "Audition selected score\tA";
    }
    return detail;
}

void EditHistory::Action::paintButton(Graphics& g, bool over, bool down) {
    if (isEnabled() && (over || down)) {
        g.setColour(down ? palette.areaSelection : palette.raisedSurface);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.f);
    }
    auto area = getLocalBounds().reduced(6, 0);
    g.setColour(!isEnabled() ? palette.mutedText : icon == Icon::History ? palette.copper : palette.text);
    if (icon == Icon::Earlier || icon == Icon::Later) {
        paintIcon(g, icon, area.getCentre().toFloat(), 17.f);
        return;
    }
    if (getToggleState()) {
        g.setColour(palette.master);
    }
    const auto centre = area.removeFromLeft(22).getCentre().toFloat();
    if (icon == Icon::History) {
        g.drawEllipse(Rectangle<float>(15, 15).withCentre(centre), 2.f);
        g.fillEllipse(Rectangle<float>(6, 6).withCentre(centre));
    } else {
        paintIcon(g, icon, centre, 20.f);
    }
    area.removeFromLeft(2);
    g.setFont(Theme::boldFont(14.f));
    g.drawText(getButtonText(), area, Justification::centredLeft);
}

void EditHistory::paintSubject(Graphics& g, const String& name) const {
    auto tools = getLocalBounds().withY(viewport.getBottom()).withHeight(header);
    g.setColour(palette.rulerSurface);
    g.fillRect(tools);
    g.setColour(palette.border);
    g.fillRect(tools.removeFromTop(1));
    g.setFont(Theme::boldFont(15.f));
    auto label = tools.withLeft(other.getRight() + 6).withRight(restore.getX() - 8);
    const auto width = GlyphArrangement::getStringWidthInt(g.getCurrentFont(), name);
    g.setColour(palette.periwinkle);
    g.drawText(loading ? "Loading..." : name, label.removeFromLeft(loading ? 85 : width + 10), Justification::centredLeft);
    g.setFont(FontOptions(13.f));
    g.setColour(palette.mutedText);
    g.drawText(model.points[after.index].branch, label, Justification::centredLeft);
}

void EditHistory::paint(Graphics& g) {
    auto area = getLocalBounds();
    const auto top = area.removeFromTop(2 * header);
    const auto bottom = area.removeFromBottom(footer);
    const Columns columns(area.removeFromTop(columnsHeight).withWidth(tree.getWidth()), railWidth);
    g.setColour(palette.rulerSurface);
    g.fillRect(top);
    g.fillRect(bottom);
    g.setColour(palette.border);
    g.fillRect(top.withTop(top.getBottom() - 1));
    g.fillRect(0, details().getBottom(), getWidth(), 1);
    g.fillRect(bottom.withHeight(1));
    g.setColour(palette.canvasBackground);
    g.fillRoundedRectangle(all.getBounds().getUnion(saved.getBounds()).toFloat(), all.getHeight() * .5f);
    g.setFont(FontOptions(14.f));
    g.setColour(palette.mutedText);
    if (undo.isEnabled()) {
        g.drawText(undo.detail, bottom.withLeft(redo.getRight() + 10).withRight(headphones.getX() - 8),
                Justification::centredLeft);
    }
    g.setFont(Theme::boldFont(16.f));
    g.setColour(palette.master);
    paintIcon(g, Icon::History, { 22.f, header / 2.f }, 20.f);
    g.setColour(palette.text);
    g.drawText("Edit history", 39, 0, jump.getX() - 43, header, Justification::centredLeft);
    g.setColour(palette.mutedText);
    g.setFont(FontOptions(13.f));
    g.drawText("Edit", columns.edit, Justification::centredLeft);
    g.drawText("Object", columns.subject, Justification::centredLeft);
    g.drawText("Change", columns.change, Justification::centredLeft);
    g.drawText("Age", columns.age, Justification::centredRight);
}

EditHistory::TreeView::TreeView(EditHistory& history) : owner(history) {
    setName("History branches");
    setMouseCursor(MouseCursor::PointingHandCursor);
    startTimer(10000);
}

void EditHistory::TreeView::timerCallback() {
    if (isShowing()) {
        repaint();
        owner.updateCurrent();
    }
}

void EditHistory::TreeView::moved() {
    setHover(-1);
}

Rectangle<int> EditHistory::TreeView::rowBounds(int index) const {
    return { 0, owner.nodes[index].row * rowHeight, getWidth(), rowHeight };
}

Rectangle<int> EditHistory::TreeView::disclosure(int index) const {
    const auto run = owner.model.points[index].run;
    if (run.isEmpty() || index != run.getEnd() - 1 || owner.saved.getToggleState()) {
        return {};
    }
    const Columns columns(rowBounds(index), owner.railWidth);
    return columns.edit.withWidth(44);
}

int EditHistory::TreeView::hit(Position at) const {
    const int row = at.y / rowHeight;
    return getLocalBounds().contains(at) && row < (int) owner.visible.size() ? owner.visible[row] : -1;
}

void EditHistory::TreeView::mouseMove(const MouseEvent& event) {
    pointer = event.getPosition();
    setHover(hit(pointer));
}

void EditHistory::TreeView::setHover(int index) {
    if (index != hover) {
        hover = index;
        repaint();
    }
}

String EditHistory::TreeView::getTooltip() {
    if (hover < 0) {
        return {};
    }
    const auto& point = owner.model.points[hover];
    const auto count = disclosure(hover);
    if (count.contains(pointer)) {
        return owner.nodes[hover].collapsed ? "Expand " + String(point.run.getLength()) + " edits" : String("Collapse edits");
    }
    const Columns cells(rowBounds(hover), owner.railWidth);
    const auto& start = owner.nodes[hover].collapsed ? owner.model.points[point.run.getStart()] : point;
    const auto hidden = [&](Rectangle<int> cell, const String& text) {
        return cell.contains(pointer) && clipped(text, cell.getWidth());
    };
    const auto label = caption(point, owner.nodes[hover].collapsed);
    if (hidden(cells.edit.withTrimmedLeft(count.getWidth()), label)) {
        return label;
    }
    const auto subject = (point.kind + " " + point.subject).trim();
    if (hidden(cells.subject, subject)) {
        return subject;
    }
    const auto change = point.changeFrom(start);
    if (hidden(cells.change, change)) {
        return change;
    }
    if (pointer.x < owner.railWidth && point.retainedLabel.isEmpty()) {
        return point.branch;
    }
    return pointer.x < owner.railWidth ? point.retainedLabel : String();
}

void EditHistory::TreeView::mouseExit(const MouseEvent&) {
    setHover(-1);
}

void EditHistory::TreeView::mouseDown(const MouseEvent& event) {
    const auto at = event.getPosition();
    const auto index = hit(at);
    if (index >= 0 && disclosure(index).contains(at)) {
        owner.toggleRun(index);
    } else if (index >= 0) {
        owner.choose(index);
    }
}

float EditHistory::TreeView::laneX(int lane) const {
    return 16.f + owner.laneSpacing * lane;
}

Colour EditHistory::TreeView::laneColour(int lane) const {
    const auto& theme = owner.palette;
    return lane == 0 ? theme.master : theme.tracks[1 + (lane - 1) % (theme.tracks.size() - 1)];
}

void EditHistory::TreeView::drawEdge(Graphics& g, int index) {
    const auto& node = owner.nodes[index];
    if (node.parent < 0) {
        return;
    }
    const float y = (float) rowBounds(index).getCentreY();
    const float end = (float) rowBounds(node.parent).getCentreY();
    if (y > g.getClipBounds().getBottom() || end < g.getClipBounds().getY()) {
        return;
    }
    const float x = laneX(node.lane);
    const float to = laneX(owner.nodes[node.parent].lane);
    g.setColour(laneColour(node.lane));
    g.fillRect(x - 1.f, y, 2.f, end - y - (x == to ? 0.f : 30.f));
    if (x != to) {
        Path fork;
        fork.startNewSubPath(x, end - 30.f);
        fork.cubicTo(x, end - 12.f, to, end - 18.f, to, end);
        g.strokePath(fork, PathStrokeType(2.f));
    }
}

void EditHistory::TreeView::drawRow(Graphics& g, int index, Time now) {
    const auto& theme = owner.palette;
    const auto& point = owner.model.points[index];
    const auto& node = owner.nodes[index];
    const bool current = owner.model.current == index;
    auto area = rowBounds(index);
    const auto ink = laneColour(node.lane);
    const auto marker = Rectangle<float>(9, 9).withCentre({ laneX(node.lane), (float) area.getCentreY() });
    g.setColour(theme.canvasBackground);
    g.fillEllipse(marker.expanded(2.f));
    g.setColour(ink);
    if (point.named) {
        Path diamond;
        diamond.addPolygon(marker.getCentre(), 4, 6.f);
        g.fillPath(diamond);
    } else if (point.revision || point.dayCheckpoint || point.fork || (index > owner.model.current && !point.lane)) {
        g.drawEllipse(marker, 2.f);
    } else {
        g.fillEllipse(marker);
    }
    if (current) {
        g.setColour(theme.copper);
        g.drawEllipse(marker.expanded(4.5f), 2.f);
    }
    const Columns cells(area, owner.railWidth);
    g.setColour(theme.border);
    g.fillRect(area.removeFromBottom(1).withTrimmedLeft(owner.railWidth).withTrimmedRight(8));
    g.setColour(theme.mutedText);
    g.setFont(FontOptions(13.f));
    g.drawText(HistoryTimeline::age(point.created, now), cells.age, Justification::centredRight);
    if (!cells.icon.isEmpty() && (point.icon || point.fork)) {
        paintIcon(g, point.icon.value_or(Icon::History), cells.icon.getCentre().toFloat().translated(-2.f, 0.f), 17.f);
    }
    g.setFont(FontOptions(14.f));
    auto subject = cells.subject;
    if (point.kind.isNotEmpty()) {
        const auto width = GlyphArrangement::getStringWidthInt(g.getCurrentFont(), point.kind);
        g.setColour(theme.text);
        g.drawText(point.kind, subject.removeFromLeft(width + 4), Justification::centredLeft);
    }
    g.setColour(theme.periwinkle);
    g.drawText(point.subject, subject, Justification::centredLeft);
    const auto count = disclosure(index);
    if (!count.isEmpty()) {
        g.setColour(theme.mutedText);
        auto text = count;
        const auto centre = text.removeFromLeft(21).getCentre().toFloat();
        {
            Graphics::ScopedSaveState save(g);
            if (!node.collapsed) {
                g.addTransform(AffineTransform::rotation(MathConstants<float>::halfPi, centre.x, centre.y));
            }
            paintIcon(g, Icon::Later, centre, 15.f);
        }
        g.drawText(String(point.run.getLength()), text, Justification::centredLeft);
    }
    const auto& start = node.collapsed ? owner.model.points[point.run.getStart()] : point;
    g.setColour(theme.text);
    g.drawText(caption(point, node.collapsed), cells.edit.withTrimmedLeft(count.getWidth()), Justification::centredLeft);
    g.setColour(theme.selectionOutline);
    g.drawText(point.changeFrom(start), cells.change, Justification::centredLeft);
}

void EditHistory::TreeView::paint(Graphics& g) {
    const auto clip = g.getClipBounds();
    const auto& theme = owner.palette;
    const int first = jmax(0, clip.getY() / rowHeight);
    const int last = jmin((int) owner.visible.size(), clip.getBottom() / rowHeight + 1);
    for (int i = first; i < last; ++i) {
        const auto index = owner.visible[i];
        if (index == owner.after.index || index == hover) {
            const auto area = rowBounds(index);
            g.setColour(index == owner.after.index ? theme.canvasBackground.interpolatedWith(theme.areaSelection, .64f)
                    : theme.raisedSurface);
            g.fillRect(area);
            if (index == owner.after.index) {
                g.setColour(theme.periwinkle);
                g.fillRect(area.withWidth(3));
            }
        }
    }
    // One edge can enter the clip from above on each rail.
    for (const auto& rail : owner.rails) {
        auto it = std::lower_bound(rail.begin(), rail.end(), first,
                [&](int index, int row) { return owner.nodes[index].row < row; });
        if (it != rail.begin()) {
            --it;
        }
        while (it != rail.end() && owner.nodes[*it].row < last) {
            drawEdge(g, *it++);
        }
    }
    const auto now = Time::getCurrentTime();
    for (int i = first; i < last; ++i) {
        drawRow(g, owner.visible[i], now);
    }
}

}
