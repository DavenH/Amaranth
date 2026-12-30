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
    rows.resize(model.lanes);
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
    for (auto* button : std::initializer_list<TextButton*> { &all, &saved, &pin, &previous, &next, &headphones, &branch, &restore }) {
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
    headphones.setTooltip("Audition history. Edits use matching live plug-in settings.\tA");
    headphones.onClick = [this] {
        if (headphones.getToggleState()) {
            stopListening();
        } else {
            headphones.setToggleState(true, dontSendNotification);
            listen(false);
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
    return header + actionHeight + strip + jlimit(38, 140, model.lanes * 34);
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
    viewport.setBounds(area);
    layoutTree();
    reveal(hearBefore ? before.index : after.index);
    positionActions();
}

void EditHistory::filter(bool checkpoints) {
    tree.setHover(-1);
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
        if (!checkpoints || point.revision || point.fork || point.dayCheckpoint || point.end || i == model.current
                || i == before.index || i == after.index || point.parent < 0) {
            node.column = (int) visible.size();
            visible.push_back(i);
            const int lane = point.lane;
            const int offset = lane % 2 ? -(lane + 1) / 2 : lane / 2;
            rows[model.lanes / 2 + offset].push_back(i);
        }
    }
    layoutTree();
    choose(after.index, false, true);
    repaint();
}

void EditHistory::layoutTree() {
    if (viewport.getLocalBounds().isEmpty()) {
        return;
    }
    const int minimum = 2 * inset + 34 * ((int) visible.size() - 1);
    const int scrollbar = viewport.getScrollBarThickness();
    axis.layout(model, visible, getLocalBounds().removeFromBottom(strip));
    const int minimumHeight = model.lanes * laneHeight;
    const bool vertical = minimumHeight > viewport.getHeight() - (minimum > viewport.getWidth() ? scrollbar : 0);
    const int content = jmax(minimum, viewport.getWidth() - (vertical ? scrollbar : 0));
    const bool horizontal = content + (vertical ? scrollbar : 0) > viewport.getWidth();
    const int height = jmax(minimumHeight, viewport.getHeight() - (horizontal ? scrollbar : 0));
    viewport.setScrollBarsShown(vertical, horizontal);
    tree.setSize(content, height);
    const float spacing = (float) (content - 2 * inset) / jmax(1, (int) visible.size() - 1);
    const float row = (float) height / model.lanes;
    for (int r = 0; r < model.lanes; ++r) {
        const int y = roundToInt((r + .5f) * row);
        for (int i : rows[r]) {
            nodes[i].at = { inset + roundToInt(nodes[i].column * spacing), y };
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
    int right = at.x + inset;
    const int other = index == after.index ? before.index : after.index;
    const int second = nodes[other].at.x;
    if (std::abs(at.x - second) + 2 * inset <= bounds.getWidth()) {
        left = jmin(left, second - inset);
        right = jmax(right, second + inset);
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
    return getLocalArea(&tree, Rectangle<int>(30, 30).withCentre(at));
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
    g.drawText(point.label, area.withTrimmedRight(8), Justification::centredLeft);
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
    const float height = (float) tree.getHeight() / model.lanes;
    const int top = viewport.getY() - viewport.getViewPositionY();
    for (int i = 0; i < model.lanes; ++i) {
        if (rows[i].empty()) {
            continue;
        }
        const int index = rows[i].front();
        const auto& point = model.points[index];
        const int y = top + nodes[index].at.y;
        const int start = top + roundToInt(height * i);
        g.setColour(laneColour(point.lane));
        g.fillRect(0, start, getWidth(), top + roundToInt(height * (i + 1)) - start);
        g.setColour(point.lane == 0 ? palette.text : palette.mutedText);
        g.setFont(FontOptions(15.f, point.lane == 0 ? Font::bold : Font::plain));
        g.drawText(point.retainedLabel.isEmpty() ? point.branch : point.retainedLabel,
                6, y - 11, viewport.getX() - 6, 22, Justification::centredRight);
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
    int prior = model.points[b].before;
    if (saved.getToggleState() && (!model.points[b].revision || (prior >= 0 && nodes[prior].column < 0))) {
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
            [&](int i, int x) { return owner.nodes[i].at.x < x; });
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
        if (!dragged && draggingA && !owner.pin.getToggleState()) {
            owner.choose(hit(event.getPosition()), false, false);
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
    if (owner.model.points[index].retainedLabel.isNotEmpty()) {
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
        }
    }
}

}
