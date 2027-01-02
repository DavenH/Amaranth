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
    setInterceptsMouseClicks(false, true);
    addAndMakeVisible(viewport);
    viewport.setComponentID("branches");
    viewport.setViewedComponent(&tree, false);
    viewport.setScrollBarThickness(9);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollOnDragEnabled(false);
    viewport.setWantsKeyboardFocus(false);
    configureControls();
    lookAndFeelChanged();
    reset({});
}

EditHistory::~EditHistory() {
    stopListening();
}

void EditHistory::refresh(HistoryTimeline timeline) {
    stopListening();
    const auto id = follow ? String() : model.points[after.index].id;
    model = std::move(timeline);
    reset(id);
}

void EditHistory::reset(const String& selection) {
    priorScores.setVisible(model.priorScores > 0);
    before = {};
    after = {};
    after.index = model.current;
    follow = true;
    if (selection.isNotEmpty()) {
        for (int i = 0; i < (int) model.points.size(); ++i) {
            if (model.points[i].id == selection) {
                after.index = i;
                follow = false;
                break;
            }
        }
    }
    hearBefore = false;
    filter();
    resized();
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

void EditHistory::configureControls() {
    for (auto* button : std::initializer_list<Button*> { &all, &main, &saved, &priorScores, &headphones, &more,
            &restore, &jump, &undo, &redo, &other, &previous }) {
        addAndMakeVisible(button);
        button->setWantsKeyboardFocus(false);
    }
    for (auto* button : { &more, &restore }) {
        button->setColour(TextButton::buttonColourId, palette.surface.interpolatedWith(palette.master, .14f));
        button->setColour(TextButton::textColourOffId, palette.master);
    }
    restore.setConnectedEdges(Button::ConnectedOnRight);
    more.setConnectedEdges(Button::ConnectedOnLeft);
    more.setButtonText(String::fromUTF8("⌄"));
    more.setTooltip("More actions");
    restore.onClick = [this] {
        if (usePoint) {
            usePoint(target(hearBefore), false);
        }
    };
    more.onClick = [this] {
        auto menu = actions();
        menu.setLookAndFeel(&getLookAndFeel());
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&more)
                .withTargetScreenArea(more.getScreenBounds()).withDeletionCheck(*this));
    };
    headphones.setVisible((bool) audition);
    headphones.onClick = [this] {
        if (headphones.getToggleState()) {
            stopListening();
        } else {
            headphones.setToggleState(true, dontSendNotification);
            if (auditionChanged) {
                auditionChanged();
            }
            listen();
        }
    };
    priorScores.setColour(ToggleButton::textColourId, palette.text);
    priorScores.setColour(ToggleButton::tickColourId, palette.master);
    priorScores.setColour(ToggleButton::tickDisabledColourId, palette.mutedText);
    priorScores.setComponentID("priorScores");
    priorScores.setClickingTogglesState(true);
    priorScores.onClick = [this] { filter(); };
    for (auto* button : { &all, &main, &saved }) {
        button->onClick = [this, button] {
            for (auto* option : { &all, &main, &saved }) {
                option->setToggleState(option == button, dontSendNotification);
            }
            filter();
        };
    }
    all.setToggleState(true, dontSendNotification);
    jump.onClick = [this] { choose(model.current, true); };
    other.onClick = [this] { choose(otherIndex); };
    previous.onClick = [this] { choose(previousIndex); };
    undo.setEnabled(false);
    redo.setEnabled(false);
}

void EditHistory::bindTravel(Button& back, Button& forward) {
    const auto bind = [&](Action& action, Button& source, int index, const String& empty) {
        const auto description = source.getTitle().fromFirstOccurrenceOf(" ", false, false);
        String summary = description.isEmpty() ? empty : description;
        if (index >= 0 && description.isNotEmpty()) {
            const auto& point = model.points[index];
            if (point.original.isNotEmpty() && point.edited.isNotEmpty()) {
                const auto edit = point.property == "gain" ? String("Set gain") : point.caption();
                summary = edit + String::fromUTF8(" → ") + (&action == &undo ? point.original : point.edited);
            }
        }
        action.describe(source.getName(), summary);
        action.setEnabled(source.isEnabled());
        action.onClick = source.onClick;
    };
    bind(undo, back, model.current, "Start of history");
    bind(redo, forward, redoIndex, "No later edit");
}

void EditHistory::lookAndFeelChanged() {
    viewport.getVerticalScrollBar().setColour(ScrollBar::thumbColourId, palette.strongBorder);
}

Rectangle<int> EditHistory::details() const {
    return getLocalBounds().withTrimmedTop(viewport.getBottom() + header).withTrimmedBottom(footer);
}

PopupMenu EditHistory::actions() {
    PopupMenu menu;
    const auto add = [&](String name, std::function<void(EditHistory&)> invoke) {
        menu.addItem(name, [safe = SafePointer<EditHistory>(this), id = target(false).point.id,
                first = hearBefore, invoke] {
            if (safe && safe->target(false).point.id == id && safe->hearBefore == first) {
                invoke(*safe);
            }
        });
    };
    if (usePoint) {
        add("New variation from here", [](EditHistory& h) { h.usePoint(h.target(h.hearBefore), true); });
    }
    if (retrieveNotes) {
        add("Restore selected notes", [](EditHistory& h) {
            if (h.retrieveNotes) {
                h.retrieveNotes();
            }
        });
    }
    if (usePoint && !hearBefore && before.score.isObject() && !target(true).current && before.index != after.index) {
        add("Restore score before edit", [](EditHistory& h) { h.usePoint(h.target(true), false); });
    }
    if (alternativeIndex >= 0) {
        menu.addSeparator();
        add("Other choice at this fork", [](EditHistory& h) { h.choose(h.alternativeIndex); });
    }
    return menu;
}

void EditHistory::resized() {
    auto area = getLocalBounds();
    jump.setBounds(area.removeFromTop(header).withTrimmedRight(50).removeFromRight(134));
    auto filters = area.removeFromTop(header).reduced(10, 5);
    if (priorScores.isVisible()) {
        priorScores.setBounds(filters.removeFromRight(112));
        filters.removeFromRight(6);
    }
    const int width = filters.getWidth() / 3;
    all.setBounds(filters.removeFromLeft(width));
    main.setBounds(filters.removeFromLeft(width));
    saved.setBounds(filters);

    area.removeFromTop(columnsHeight);
    auto actions = area.removeFromBottom(footer).reduced(6, 2);
    undo.setBounds(actions.removeFromLeft(76));
    redo.setBounds(actions.removeFromLeft(76));
    headphones.setBounds(actions.removeFromRight(108));

    // Split the available height evenly, leaving any partial row to the preview.
    const int rows = jmax(1, (area.getHeight() - header) / (2 * rowHeight));
    viewport.setBounds(area.removeFromTop(rows * rowHeight));
    auto tools = area.removeFromTop(header).reduced(12, 5);
    previous.setBounds(tools.removeFromLeft(30));
    other.setBounds(tools.removeFromLeft(30));
    more.setBounds(tools.removeFromRight(32));
    restore.setBounds(tools.removeFromRight(116));
    layoutTree();
    reveal(after.index);
    positionActions();
}

bool EditHistory::hiddenScore(int index) const {
    return index >= 0 && model.points[index].priorScore && !priorScores.getToggleState();
}

void EditHistory::filter() {
    tree.setHover(-1);
    const auto& points = model.points;
    int pick = after.index;
    if (hiddenScore(pick) || (main.getToggleState() && points[pick].lane != 0)) {
        pick = model.current;
    }
    nodes.assign(points.size(), {});
    visible.clear();
    redoIndex = -1;
    for (int index : { model.current, pick }) {
        const auto run = points[index].run;
        if (!run.isEmpty() && index != run.getEnd() - 1) {
            expanded.insert(points[run.getStart()].id);
        }
    }
    // Skip filtered rows for drawing only. Comparison always follows the recorded edit.
    int lanes = 1;
    for (int i = 0; i < (int) points.size(); ++i) {
        const auto& point = points[i];
        auto& node = nodes[i];
        if (point.before == model.current && !point.revision && point.lane == 0) {
            redoIndex = i;
        }
        node.parent = point.parent;
        if (node.parent >= 0 && nodes[node.parent].row < 0) {
            node.parent = nodes[node.parent].parent;
        }
        if (hiddenScore(i) || (main.getToggleState() && point.lane != 0)) {
            continue;
        }
        if (saved.getToggleState()) {
            if (!point.revision && !point.fork && !point.dayCheckpoint && !point.end && i != model.current
                    && i != pick && point.parent >= 0) {
                continue;
            }
        } else if (!point.run.isEmpty()) {
            const int last = point.run.getEnd() - 1;
            const auto& key = points[point.run.getStart()].id;
            node.collapsed = !expanded.count(key);
            if (node.collapsed && i != last) {
                continue;
            }
        }
        node.row = (int) visible.size();
        node.lane = point.lane;
        if (node.parent >= 0) {
            auto& parent = nodes[node.parent];
            if (parent.next >= 0 && points[parent.next].lane != point.lane) {
                nodes[parent.next].alternative = i;
                node.alternative = parent.next;
            }
            if (parent.next < 0 || points[node.parent].lane == point.lane) {
                parent.next = i;
            }
        }
        lanes = jmax(lanes, node.lane + 1);
        visible.push_back(i);
    }
    rails.assign(lanes, {});
    railWidth = 32 + 12 * jmin(5, lanes - 1);
    laneSpacing = (float) (railWidth - 32) / jmax(1, lanes - 1);
    std::reverse(visible.begin(), visible.end());
    for (int row = 0; row < (int) visible.size(); ++row) {
        auto& node = nodes[visible[row]];
        node.row = row;
        rails[node.lane].push_back(visible[row]);
    }
    layoutTree();
    choose(pick, follow || pick != after.index);
    updateCurrent();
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
        if (run.contains(model.current) && model.current != last) {
            return false;
        }
        if (run.contains(after.index) && after.index != last) {
            choose(last);
        }
        expanded.erase(id);
    }
    filter();
    return true;
}

void EditHistory::layoutTree() {
    const int height = rowHeight * (int) visible.size();
    const int bar = height > viewport.getHeight() ? viewport.getScrollBarThickness() : 0;
    tree.setSize(jmax(0, viewport.getWidth() - bar), height);
    tree.repaint();
}

void EditHistory::reveal(int index) {
    if (index < 0 || viewport.getHeight() < rowHeight) {
        return;
    }
    const auto row = tree.rowBounds(index);
    viewport.setViewPosition(0, jlimit(row.getBottom() - viewport.getHeight(), row.getY(), viewport.getViewPositionY()));
}

Rectangle<int> EditHistory::hoverBounds() const {
    return tree.hover < 0 ? Rectangle<int>() : getLocalArea(&tree, tree.rowBounds(tree.hover));
}

bool EditHistory::keyPressed(const KeyPress& key) {
    if (key == KeyPress::returnKey) {
        return toggleRun(after.index);
    }
    if (audition && key == KeyPress('A')) {
        headphones.onClick();
        return true;
    }
    int row = nodes[after.index].row;
    if (key == KeyPress::upKey || key == KeyPress::rightKey) {
        --row;
    } else if (key == KeyPress::downKey || key == KeyPress::leftKey) {
        ++row;
    } else if (key == KeyPress::homeKey || key == KeyPress::endKey) {
        row = key == KeyPress::homeKey ? 0 : (int) visible.size() - 1;
    } else {
        return false;
    }
    if (isPositiveAndBelow(row, (int) visible.size())) {
        choose(visible[row]);
    }
    return true;
}

void EditHistory::choose(int index, bool trackCurrent) {
    if (index < 0) {
        return;
    }
    follow = trackCurrent;
    const auto& point = model.points[index];
    const int start = nodes[index].collapsed ? point.run.getStart() : index;
    int prior = model.points[start].before;
    if (hiddenScore(prior)) {
        prior = nodes[index].parent;
    }
    hearBefore = false;
    compare(prior < 0 ? index : prior, index);
    if (markerMoved) {
        markerMoved(false);
    }
    reveal(index);
    updateLinks();
    positionActions();
    listen();
    repaint();
}

void EditHistory::updateLinks() {
    const auto& node = nodes[after.index];
    previousIndex = node.parent;
    otherIndex = node.next;
    alternativeIndex = node.alternative;
    const auto label = [&](int index) {
        const auto& point = model.points[index];
        return (point.caption() + "  " + point.subject + "  " + point.edited).trim();
    };
    previous.setEnabled(previousIndex >= 0);
    if (previousIndex >= 0) {
        previous.describe("Previous on this path", label(previousIndex));
    }
    other.setEnabled(otherIndex >= 0);
    if (otherIndex >= 0) {
        other.describe("Next on this path", label(otherIndex));
    }
}

void EditHistory::updateCurrent() {
    const auto& current = model.points[model.current];
    jump.describe("Go to current", current.branch + "  " + HistoryTimeline::age(current.created, Time::getCurrentTime()));
}

void EditHistory::selectSide(bool first) {
    hearBefore = first;
    positionActions();
    listen();
}

void EditHistory::positionActions() {
    const int index = hearBefore ? before.index : after.index;
    const bool show = usePoint && index >= 0 && target(hearBefore).score.isObject();
    more.setEnabled(show);
    restore.setEnabled(show && index != model.current);
    restore.setTooltip(hearBefore ? "Restore score before edit" : "Restore score after edit");
}

void EditHistory::stopListening() {
    loading = false;
    if (headphones.getToggleState()) {
        headphones.setToggleState(false, dontSendNotification);
        requested = -1;
        if (auditionChanged) {
            auditionChanged();
        }
        audition({}, {});
        repaint();
    }
}

void EditHistory::listen() {
    if (!headphones.getToggleState()) {
        return;
    }
    repaint();
    const int index = hearBefore ? before.index : after.index;
    if (requested == index) {
        return;
    }
    requested = index;
    loading = true;
    audition(model.points[index].request(), [self = SafePointer<EditHistory>(this)](String error) {
        if (self) {
            self->loading = false;
            if (error.isNotEmpty()) {
                self->headphones.setToggleState(false, dontSendNotification);
                self->requested = -1;
                if (self->auditionChanged) {
                    self->auditionChanged();
                }
            }
            self->repaint();
        }
    });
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

}
