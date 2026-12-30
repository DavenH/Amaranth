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

void EditHistory::Action::paintButton(Graphics& g, bool over, bool down) {
    if (isEnabled() && (over || down)) {
        g.setColour(down ? palette.areaSelection : palette.raisedSurface);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.f);
    }
    auto area = getLocalBounds().reduced(8, 0);
    g.setColour(!isEnabled() ? palette.mutedText : icon == Icon::History ? palette.copper : palette.text);
    const auto centre = area.removeFromLeft(22).getCentre().toFloat();
    if (icon == Icon::History) {
        g.drawEllipse(Rectangle<float>(15, 15).withCentre(centre), 2.f);
        g.fillEllipse(Rectangle<float>(6, 6).withCentre(centre));
    } else {
        paintIcon(g, icon, centre, 20.f);
    }
    area.removeFromLeft(6);
    g.setFont(FontOptions(15.f, Font::bold));
    g.drawText(getButtonText(), area.removeFromTop(area.getHeight() / 2).translated(0, 2), Justification::centredLeft);
    g.setFont(FontOptions(14.f));
    g.setColour(palette.mutedText);
    g.drawText(detail, area.translated(0, -1), Justification::centredLeft);
}

void EditHistory::paint(Graphics& g) {
    auto area = getLocalBounds();
    auto bar = area.removeFromTop(header);
    auto bottom = area.removeFromBottom(footer);
    const int split = viewport.getWidth();
    g.setColour(palette.rulerSurface);
    g.fillRect(bar);
    g.fillRect(bottom);
    g.setColour(palette.border);
    g.fillRect(bar.withHeight(1).withBottomY(header));
    g.fillRect(bottom.withHeight(1));
    g.fillRect(split, 0, 1, bottom.getY());
    for (auto* action : { &undo, &redo }) {
        g.fillRect(action->getX(), bottom.getY() + 9, 1, footer - 18);
    }
    g.fillRect(split, details().getBottom(), getWidth() - split, 1);
    g.setFont(FontOptions(16.f, Font::bold));
    if (all.getX() > 124) {
        g.setColour(palette.master);
        paintIcon(g, Icon::History, { 22.f, header / 2.f }, 20.f);
        g.setColour(palette.text);
        g.drawText("Edit history", 39, 0, all.getX() - 43, header, Justification::centredLeft);
    }
    g.setColour(palette.mutedText);
    paintIcon(g, Icon::Slider, { split + 22.f, header / 2.f }, 20.f);
    g.setColour(palette.text);
    g.drawText("Edit details", split + 39, 0, 98, header, Justification::centredLeft);
    const auto& point = model.points[after.index];
    g.setFont(FontOptions(14.f));
    g.setColour(palette.mutedText);
    const int width = headphones.getX() - split - 144;
    if (width > 46) {
        g.drawText(loading ? "Loading..." : point.branch, split + 134, 0, width, header, Justification::centredRight);
    }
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
    return rowBounds(index).withTrimmedRight(104).removeFromRight(56).reduced(0, 6);
}

int EditHistory::TreeView::hit(Position at) const {
    const int row = at.y / rowHeight;
    return getLocalBounds().contains(at) && row < (int) owner.visible.size() ? owner.visible[row] : -1;
}

void EditHistory::TreeView::mouseMove(const MouseEvent& event) {
    const auto at = event.getPosition();
    const int index = hit(at);
    overCount = index >= 0 && disclosure(index).contains(at);
    setHover(index);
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
    if (overCount) {
        return owner.nodes[hover].collapsed ? "Expand " + String(point.run.getLength()) + " edits" : String("Collapse edits");
    }
    const auto label = point.description();
    return label + " in " + point.branch + "\t" + HistoryTimeline::age(point.created, Time::getCurrentTime());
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
    return 19.f + owner.laneSpacing * lane;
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
    area.removeFromLeft(owner.railWidth);
    area.removeFromRight(12);
    g.setColour(theme.border);
    g.fillRect(area.removeFromBottom(1));
    auto right = area.removeFromRight(90);
    auto stamp = right.removeFromBottom(22);
    g.setFont(FontOptions(13.f));
    g.setColour(theme.mutedText);
    g.drawText(HistoryTimeline::age(point.created, now), stamp.translated(0, -2), Justification::centredRight);
    g.setColour(current ? theme.copper : ink);
    g.setFont(FontOptions(13.f, Font::bold));
    const auto tag = current ? String("Current") : index == owner.redoIndex ? String("Next redo")
            : point.priorScore ? point.retainedLabel
            : point.retainedLabel.isNotEmpty() ? String("Alternative")
            : point.branch != owner.model.points[owner.model.current].branch ? point.branch : String();
    g.drawText(tag, right.translated(0, 2), Justification::centredRight);
    const auto count = disclosure(index);
    if (!count.isEmpty()) {
        area.setRight(count.getX());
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
    g.setColour(theme.text);
    g.setFont(FontOptions(15.f, Font::bold));
    const auto label = node.collapsed ? String(point.run.getLength()) + " edits  " + point.subject : point.description();
    g.drawText(label, area.removeFromTop(24).translated(0, 2), Justification::centredLeft);
    const auto& start = node.collapsed ? owner.model.points[point.run.getStart()] : point;
    auto detail = point.subject.isNotEmpty() && !label.contains(point.subject) ? point.subject : point.branch;
    if (point.edited.isNotEmpty() && start.original.isNotEmpty()) {
        detail = start.original + String::fromUTF8(" → ") + point.edited;
    }
    g.setFont(FontOptions(14.f));
    g.setColour(index == owner.after.index ? theme.text : theme.mutedText);
    g.drawText(detail, area.translated(0, -2), Justification::centredLeft);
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
