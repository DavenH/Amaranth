#include <algorithm>

#include "UI/EditHistory.h"

namespace Daw {

using namespace juce;

EditHistory::EditHistory(const Theme& theme, HistoryTimeline timeline, Reader reader, Selection onSelect,
        Audition onAudition) :
        palette(theme)
    ,   model(std::move(timeline))
    ,   read(std::move(reader))
    ,   selected(std::move(onSelect))
    ,   audition(std::move(onAudition)) {
    setName("Edit history");
    addAndMakeVisible(viewport);
    viewport.setComponentID("branches");
    viewport.setViewedComponent(&tree, false);
    viewport.setScrollBarThickness(9);
    lookAndFeelChanged();
    viewport.setScrollOnDragEnabled(false);
    viewport.setWantsKeyboardFocus(false);
    configureControls();
    reset({});
}

void EditHistory::refresh(HistoryTimeline timeline) {
    stopListening();
    const auto pinnedId = pin.getToggleState() ? model.points[before.index].id : String();
    model = std::move(timeline);
    reset(pinnedId);
}

void EditHistory::reset(const String& pinnedId) {
    tree.acquired = false;
    highlighted.clear();
    nodes.assign(model.points.size(), {});
    priorScores.setVisible(model.priorScores > 0);
    if (model.priorScores == 0) {
        priorScores.setToggleState(false, dontSendNotification);
    }
    before = {};
    after = {};
    after.index = model.current;
    const int prior = model.points[model.current].before;
    before.index = prior < 0 ? model.current : prior;
    hearBefore = false;
    if (pinnedId.isNotEmpty()) {
        const auto it = std::find_if(model.points.begin(), model.points.end(), [&](const auto& point) {
            return point.id == pinnedId;
        });
        if (it != model.points.end() && it->id != model.points[model.current].id) {
            before.index = (int) (it - model.points.begin());
        } else {
            pin.setToggleState(false, dontSendNotification);
        }
    }
    filter(saved.getToggleState());
}

String EditHistory::forkDescription() const {
    const auto& point = model.points[after.index];
    if (point.fork && point.before == before.index && before.score.isObject() && after.score.isObject()) {
        return point.branch + " starts here with the same score as " + model.points[before.index].branch + ".";
    }
    return {};
}

EditHistory::Target EditHistory::target(bool first) const {
    const auto& side = first ? before : after;
    return { model.points[side.index], side.score, first, side.index == model.current };
}

EditHistory::~EditHistory() {
    stopListening();
}

void EditHistory::configureControls() {
    for (auto* button : std::initializer_list<TextButton*> { &all, &saved, &priorScores, &pin, &previous, &next,
            &headphones, &branch, &restore }) {
        addAndMakeVisible(button);
        button->setWantsKeyboardFocus(false);
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    for (auto* action : { &branch, &restore }) {
        action->onClick = [this, action] {
            if (usePoint) {
                usePoint(target(hearBefore), action == &branch);
            }
        };
    }
    headphones.setVisible((bool) audition);
    headphones.setTooltip("Audition history with recorded or matching live plug-in settings.\tA");
    headphones.onClick = [this] {
        if (headphones.getToggleState()) {
            stopListening();
        } else {
            headphones.setToggleState(true, dontSendNotification);
            listen(false);
        }
    };
    priorScores.setComponentID("priorScores");
    priorScores.setTooltip("Show scores left behind when a different project state was loaded");
    priorScores.setClickingTogglesState(true);
    priorScores.onClick = [this] {
        filter(saved.getToggleState());
        if (heightChanged) {
            heightChanged();
        }
    };
    all.setConnectedEdges(Button::ConnectedOnRight);
    saved.setConnectedEdges(Button::ConnectedOnLeft);
    all.onClick = [this] { filter(false); };
    saved.onClick = [this] { filter(true); };
    pin.onClick = [this] {
        pin.setToggleState(!pin.getToggleState(), dontSendNotification);
        choose(after.index, false, true);
    };
    previous.onClick = [this] { choose(neighbour(after.index, -1), false, true); };
    next.onClick = [this] { choose(neighbour(after.index, 1), false, true); };
}

void EditHistory::lookAndFeelChanged() {
    for (auto* button : { &branch, &restore }) {
        button->setColour(TextButton::buttonColourId, palette.surface);
        button->setColour(TextButton::textColourOffId, button == &branch ? palette.master : palette.text);
    }
    for (auto* bar : { &viewport.getHorizontalScrollBar(), &viewport.getVerticalScrollBar() }) {
        bar->setColour(ScrollBar::thumbColourId, palette.strongBorder);
    }
}

int EditHistory::preferredHeight() const {
    return header + actionHeight + strip + jlimit(38, 149, laneCount() * 34);
}

void EditHistory::resized() {
    auto area = getLocalBounds();
    auto bar = area.removeFromTop(header).reduced(12, 4);
    all.setBounds(bar.removeFromLeft(76));
    saved.setBounds(bar.removeFromLeft(104));
    bar.removeFromLeft(24);
    pin.setBounds(bar.removeFromLeft(30));
    bar.removeFromLeft(6);
    previous.setBounds(bar.removeFromLeft(30));
    next.setBounds(bar.removeFromLeft(30));
    bar.removeFromLeft(24);
    headphones.setBounds(bar.removeFromLeft(30));
    area.removeFromTop(actionHeight);
    area.removeFromBottom(strip);
    area.removeFromLeft(jlimit(116, 164, getWidth() / 8));
    priorScores.setBounds(8, header, area.getX() - 16, actionHeight);
    viewport.setBounds(area);
    layoutTree();
    reveal(hearBefore ? before.index : after.index);
    positionActions();
}

bool EditHistory::hiddenScore(int index) const {
    return index >= 0 && model.points[index].priorScore && !priorScores.getToggleState();
}

void EditHistory::filter(bool checkpoints) {
    if (hiddenScore(before.index) || hiddenScore(after.index)) {
        pin.setToggleState(false, dontSendNotification);
    }
    if (hiddenScore(after.index)) {
        after = { model.current, {} };
    }
    tree.setHover(-1);
    saved.setToggleState(checkpoints, dontSendNotification);
    all.setToggleState(!checkpoints, dontSendNotification);
    if (!checkpoints) {
        // Returning from Checkpoints or refreshing a live edit must never
        // hide an exact comparison endpoint inside a collapsed run.
        const auto expose = [&](int index) {
            const auto run = model.points[index].run;
            if (!run.isEmpty() && index < run.getEnd() - 1) {
                expanded.insert(model.points[run.getStart()].id);
            }
        };
        expose(after.index);
        if (pin.getToggleState()) {
            expose(before.index);
        }
    }
    layoutColumns(checkpoints);
    layoutTree();
    choose(after.index, false, true);
    repaint();
}

bool EditHistory::pinnedInside(Range<int> run) const {
    return pin.getToggleState() && run.contains(before.index)
            && (before.index != run.getEnd() - 1 || run.contains(after.index));
}

bool EditHistory::toggleRun(int index) {
    const auto run = model.points[index].run;
    if (saved.getToggleState() || run.isEmpty()) {
        return false;
    }
    const auto& id = model.points[run.getStart()].id;
    const int last = run.getEnd() - 1;
    if (nodes[last].collapsed) {
        expanded.insert(id);
    } else {
        if (pinnedInside(run)) {
            return false;
        }
        if (run.contains(after.index) && after.index != last) {
            choose(last, false, false);
        }
        expanded.erase(id);
    }
    filter(false);
    reveal(last);
    return true;
}

void EditHistory::layoutColumns(bool checkpoints) {
    visible.clear();
    dated.clear();
    countWidth = 0;
    rows.resize(model.lanes - (priorScores.getToggleState() ? 0 : model.priorScores));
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
        node.extra = 0;
        node.collapsed = false;
        if (hiddenScore(i)) {
            continue;
        }
        if (!checkpoints || point.revision || point.fork || point.dayCheckpoint || point.end || i == model.current
                || i == before.index || i == after.index || point.parent < 0) {
            dated.push_back(i);
            if (!checkpoints && !point.run.isEmpty()) {
                node.collapsed = !expanded.count(model.points[point.run.getStart()].id);
                if (i == point.run.getEnd() - 1) {
                    node.extra = 16 + 8 * String(point.run.getLength()).length();
                    countWidth += node.extra;
                } else if (node.collapsed) {
                    continue;
                }
            }
            node.column = (int) visible.size();
            visible.push_back(i);
            const int lane = point.lane;
            const int offset = lane % 2 ? -(lane + 1) / 2 : lane / 2;
            rows[laneCount() / 2 + offset].push_back(i);
        }
    }
}

void EditHistory::layoutTree() {
    if (viewport.getLocalBounds().isEmpty()) {
        return;
    }
    const int minimum = 2 * inset + countWidth + 34 * ((int) visible.size() - 1);
    const int scrollbar = viewport.getScrollBarThickness();
    axis.layout(model, dated, getLocalBounds().removeFromBottom(strip));
    const int minimumHeight = laneCount() * laneHeight;
    const bool vertical = minimumHeight > viewport.getHeight() - (minimum > viewport.getWidth() ? scrollbar : 0);
    const int content = jmax(minimum, viewport.getWidth() - (vertical ? scrollbar : 0));
    const bool horizontal = content + (vertical ? scrollbar : 0) > viewport.getWidth();
    const int height = jmax(minimumHeight, viewport.getHeight() - (horizontal ? scrollbar : 0));
    viewport.setScrollBarsShown(vertical, horizontal);
    tree.setSize(content, height);
    const float spacing = (float) (content - 2 * inset - countWidth) / jmax(1, (int) visible.size() - 1);
    const float row = (float) height / laneCount();
    int offset = inset;
    for (int i : visible) {
        nodes[i].at.x = offset + roundToInt(nodes[i].column * spacing);
        offset += nodes[i].extra;
    }
    for (int r = 0; r < laneCount(); ++r) {
        const int y = roundToInt((r + .5f) * row);
        for (int i : rows[r]) {
            nodes[i].at.y = y;
        }
    }
    tree.repaint();
}

void EditHistory::reveal(int index) {
    const auto at = nodes[index].at;
    const auto bounds = viewport.getViewArea();
    if (bounds.getWidth() < 2 * inset || bounds.getHeight() < laneHeight) {
        return;
    }
    int left = at.x - inset;
    int right = at.x + inset + nodes[index].extra;
    const int other = index == after.index ? before.index : after.index;
    const int second = nodes[other].at.x;
    const int otherRight = second + inset + nodes[other].extra;
    if (jmax(right, otherRight) - jmin(left, second - inset) <= bounds.getWidth()) {
        left = jmin(left, second - inset);
        right = jmax(right, otherRight);
    }
    const int x = jlimit(right - bounds.getWidth(), left, bounds.getX());
    const int y = jlimit(at.y + laneHeight / 2 - bounds.getHeight(), at.y - laneHeight / 2, bounds.getY());
    viewport.setViewPosition(x, y);
}

Rectangle<int> EditHistory::hoverBounds() const {
    if (tree.hover < 0) {
        return {};
    }
    const auto at = nodes[tree.hover].at;
    return getLocalArea(&tree, Rectangle<int>(30, 30).withCentre(at).withWidth(30 + nodes[tree.hover].extra));
}

void EditHistory::TimeAxis::layout(const HistoryTimeline& model, const std::vector<int>& visible, Rectangle<int> area) {
    bounds = area;
    counts.clear();
    first = last = {};
    for (int i : visible) {
        const auto time = model.points[i].created;
        if (time != Time()) {
            first = first == Time() ? time : jmin(first, time);
            last = last == Time() ? time : jmax(last, time);
        }
    }
    if (first == Time() || area.getWidth() <= 2 * margin) {
        return;
    }
    counts.resize(roundToInt((area.getWidth() - 2 * margin) / (float) bin) + 1);
    for (int i : visible) {
        const auto time = model.points[i].created;
        if (time != Time()) {
            ++counts[roundToInt((position(time) - margin) / bin)];
        }
    }
}

float EditHistory::TimeAxis::position(Time time) const {
    const auto fraction = first == last ? .5 : (time - first).inSeconds() / (last - first).inSeconds();
    return (float) (margin + fraction * (bounds.getWidth() - 2 * margin));
}

void EditHistory::TimeAxis::paint(Graphics& g, const Theme& palette, Time now) const {
    if (counts.empty() || !g.clipRegionIntersects(bounds)) {
        return;
    }
    auto labels = bounds.reduced(12, 0);
    const int y = bounds.getCentreY();
    g.setColour(palette.mutedText);
    g.setFont(FontOptions(13.f));
    const auto start = HistoryTimeline::age(first, now);
    const auto end = HistoryTimeline::age(last, now);
    g.drawText(start, labels.withWidth(margin - 20), Justification::centredLeft);
    if (end != start) {
        g.drawText(end, labels.removeFromRight(margin - 20), Justification::centredRight);
    }
    g.setColour(palette.border);
    g.fillRect(margin, y, bounds.getWidth() - 2 * margin, 1);
    g.setColour(palette.mutedText);
    for (int i = 0; i < (int) counts.size(); ++i) {
        if (counts[i]) {
            const int height = jmin(7, counts[i] + 1);
            g.fillRoundedRectangle((float) (margin + bin * i - 1), (float) (y - height), 3.f, 2.f * height + 1.f, 1.5f);
        }
    }
}

void EditHistory::TimeAxis::tether(Graphics& g, const Theme& palette, Position from, Time time) const {
    if (counts.empty() || time == Time()) {
        return;
    }
    const float x = position(time) + .5f;
    const float y = bounds.getCentreY() + .5f;
    const float top = from.y + 13.f;
    const float mid = (top + y) * .5f;
    Path thread;
    thread.startNewSubPath((float) from.x, top);
    thread.cubicTo((float) from.x, mid, x, mid, x, y);
    g.setColour(palette.master.withAlpha(.55f));
    g.strokePath(thread, PathStrokeType(1.5f));
    g.setColour(palette.canvasBackground);
    g.fillEllipse(x - 5.f, y - 5.f, 10.f, 10.f);
    g.setColour(palette.master);
    g.fillEllipse(x - 3.5f, y - 3.5f, 7.f, 7.f);
}

void EditHistory::paintSummary(Graphics& g, Rectangle<int> area, int index, bool first, Time now) const {
    const auto& point = model.points[index];
    const auto age = HistoryTimeline::age(point.created, now);
    paintComparisonMark(g, palette, area.removeFromLeft(24).getCentre(), first ? 0 : 2, 16);
    area.removeFromLeft(4);
    const Font font(FontOptions(14.f));
    const int width = GlyphArrangement::getStringWidthInt(font, age);
    g.setColour(palette.mutedText);
    g.setFont(font);
    g.drawText(age, area.removeFromRight(width + 2), Justification::centredRight);
    g.setColour(palette.text);
    g.setFont(FontOptions(15.f, Font::bold));
    const auto label = nodes[index].collapsed ? point.label + " (" + String(point.run.getLength()) + ")" : point.label;
    g.drawText(label, area.withTrimmedRight(8), Justification::centredLeft);
}

void EditHistory::paint(Graphics& g) {
    g.fillAll(palette.canvasBackground);
    g.setColour(palette.border);
    g.fillRect(saved.getRight() + 12, 12, 1, header - 24);
    if (headphones.isVisible()) {
        g.fillRect(next.getRight() + 12, 12, 1, header - 24);
    }
    const int right = getWidth() - 60;
    const int start = jmax(headphones.getRight() + 94, right - 624);
    auto bar = Rectangle<int>(start, 0, right - start, header);
    const auto now = Time::getCurrentTime();
    if (before.index != after.index) {
        auto first = bar.removeFromLeft(bar.getWidth() / 2);
        paintSummary(g, first.reduced(12, 0), before.index, true, now);
        g.setColour(palette.border);
        g.fillRect(bar.getX(), 10, 1, header - 20);
    }
    paintSummary(g, bar.reduced(12, 0), after.index, false, now);
    if (headphones.getToggleState()) {
        g.setColour(loading ? palette.mutedText : hearBefore ? palette.periwinkle : palette.master);
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText(loading ? "Loading…" : hearBefore ? "Before" : "After",
                headphones.getRight() + 8, 0, 90, header, Justification::centredLeft);
    }

    paintLanes(g);
    axis.paint(g, palette, now);
    if (tree.hover >= 0 && viewport.getViewArea().contains(nodes[tree.hover].at)) {
        const auto centre = getLocalPoint(&tree, nodes[tree.hover].at);
        axis.tether(g, palette, centre, model.points[tree.hover].created);
    }
}

Colour EditHistory::laneColour(int lane) const {
    const auto tint = lane == 0 ? palette.master : palette.tracks[(lane - 1) % palette.tracks.size()];
    return palette.canvasBackground.interpolatedWith(tint, palette.mesa ? .10f : .09f);
}

void EditHistory::paintLanes(Graphics& g) const {
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(0, viewport.getY(), getWidth(), viewport.getViewHeight());
    const float height = (float) tree.getHeight() / laneCount();
    const int top = viewport.getY() - viewport.getViewPositionY();
    for (int i = 0; i < laneCount(); ++i) {
        if (rows[i].empty()) {
            continue;
        }
        const int index = rows[i].back();
        const auto& point = model.points[index];
        const int y = top + nodes[index].at.y;
        const int start = top + roundToInt(height * i);
        g.setColour(laneColour(point.lane));
        g.fillRect(0, start, getWidth(), top + roundToInt(height * (i + 1)) - start);
        g.setColour(point.lane == 0 ? palette.text : palette.mutedText);
        g.setFont(FontOptions(15.f, point.lane == 0 ? Font::bold : Font::plain));
        g.drawText(point.retainedLabel.isEmpty() ? point.branch : point.retainedLabel,
                6, y - 11, viewport.getX() - 12, 22, Justification::centredRight);
    }
}

int EditHistory::neighbour(int index, int direction, bool first) const {
    const bool pinned = first || pin.getToggleState();
    const int fixed = first ? after.index : before.index;
    int column = nodes[index].column + direction;
    while (isPositiveAndBelow(column, (int) visible.size())) {
        const int candidate = visible[column];
        if (pinned ? candidate != fixed : model.points[candidate].before >= 0) {
            return candidate;
        }
        column += direction;
    }
    return -1;
}

int EditHistory::adjacentLane(int index, int direction) const {
    const auto at = nodes[index].at;
    const auto row = std::find_if(rows.begin(), rows.end(), [&](const auto& lane) {
        return !lane.empty() && nodes[lane.front()].at.y == at.y;
    });
    const int target = (int) (row - rows.begin()) + direction;
    if (!isPositiveAndBelow(target, laneCount()) || rows[target].empty()) {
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
    if (key == KeyPress::returnKey) {
        return toggleRun(hearBefore ? before.index : after.index);
    }
    if (audition && key == KeyPress('A')) {
        headphones.onClick();
    } else if (code == KeyPress::leftKey || code == KeyPress::rightKey) {
        choose(neighbour(index, code == KeyPress::leftKey ? -1 : 1, first), first, true);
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
    if ((first && index == after.index) || (!first && pin.getToggleState() && index == before.index)) {
        return;
    }
    if (!first && !pin.getToggleState() && model.points[index].before < 0 && after.index != index) {
        first = true;
    }
    if (first) {
        pin.setToggleState(true, dontSendNotification);
    }
    const bool pinned = pin.getToggleState();
    const int b = first ? after.index : index;
    const int start = nodes[b].collapsed ? model.points[b].run.getStart() : b;
    int prior = model.points[start].before;
    if (hiddenScore(prior) || (saved.getToggleState() && (!model.points[b].revision
            || (prior >= 0 && nodes[prior].column < 0)))) {
        prior = nodes[b].parent;
    }
    const int a = pinned ? (first ? index : before.index) : (prior < 0 ? b : prior);
    pin.setTooltip(pinned ? "Unpin and follow previous edit" : "Pin the earlier edit");

    if (first || b != after.index || tree.acquired) {
        hearBefore = first;
        if (markerMoved) {
            markerMoved(first);
        }
    }
    compare(a, b);
    previous.setEnabled(neighbour(b, -1) >= 0);
    next.setEnabled(neighbour(b, 1) >= 0);
    listen(tree.acquired);
    highlight();
    if (scroll) {
        reveal(index);
    }
    positionActions();
    repaint();
}

void EditHistory::selectSide(bool first) {
    hearBefore = first;
    reveal(first ? before.index : after.index);
    positionActions();
    listen(false);
}

void EditHistory::positionActions() {
    const auto index = hearBefore ? before.index : after.index;
    if (!isPositiveAndBelow(index, (int) nodes.size())) {
        return;
    }
    const auto at = nodes[index].at;
    const auto centre = getLocalPoint(&tree, at);
    const auto view = viewport.getBounds().withSize(viewport.getViewWidth(), viewport.getViewHeight());
    const bool show = usePoint && target(hearBefore).score.isObject() && view.contains(centre);
    const bool revert = index != model.current;
    branch.setVisible(show);
    restore.setVisible(show && revert);
    if (show) {
        constexpr int width = 26;
        const int group = revert ? 2 * width : width;
        const int left = jlimit(view.getX(), jmax(view.getX(), view.getRight() - group), centre.x - group / 2);
        const int y = jmax(header, centre.y - 14 - actionHeight);
        branch.setBounds(left, y, width, actionHeight);
        restore.setBounds(left + width, y, width, actionHeight);
    }
}

void EditHistory::stopListening() {
    stopTimer();
    if (headphones.getToggleState()) {
        headphones.setToggleState(false, dontSendNotification);
        requested = -1;
        audition({}, {});
        repaint();
    }
}

void EditHistory::listen(bool defer) {
    if (!headphones.getToggleState()) {
        return;
    }
    repaint();
    const int index = hearBefore ? before.index : after.index;
    if (requested == index) {
        stopTimer();
        return;
    }
    if (defer) {
        if (!isTimerRunning()) {
            startTimer(80);
        }
        return;
    }
    stopTimer();
    requested = index;
    loading = true;
    audition(model.points[index].request(), [self = SafePointer<EditHistory>(this)](String error) {
        if (self) {
            self->loading = false;
            if (error.isNotEmpty()) {
                self->headphones.setToggleState(false, dontSendNotification);
                self->requested = -1;
            }
            self->repaint();
        }
    });
}

void EditHistory::timerCallback() {
    listen(false);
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

}
