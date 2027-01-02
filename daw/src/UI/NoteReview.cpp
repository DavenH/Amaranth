#include <algorithm>

#include "Midi/NoteTools.h"
#include "Midi/PlaybackCursor.h"
#include "UI/MidiTransferView.h"
#include "UI/NoteReview.h"

namespace Daw {

using namespace juce;
using Amaranth::NoteTools;
using Amaranth::PianoRollGrid;
using Amaranth::PianoRollNote;
using Side = NoteComparison::Side;

NoteReview::Tab::Tab(const Theme& theme, int number, const String& title) :
        TextButton(title)
    ,   palette(theme)
    ,   index(number) {
    setTooltip(title + "\t" + String(index + 1));
}

static void ghostNote(Graphics& g, const Path& edge, Colour colour) {
    g.setColour(colour.withAlpha(.2f));
    g.fillPath(edge);
    g.setColour(colour);
    Path dashed;
    constexpr float pattern[] { 4.f, 2.f };
    PathStrokeType(1.f).createDashedStroke(dashed, edge, pattern, 2);
    g.fillPath(dashed);
}

static void ghostNote(Graphics& g, Rectangle<float> box, Colour colour) {
    Path edge;
    edge.addRoundedRectangle(box.reduced(.5f), 2.f);
    ghostNote(g, edge, colour);
}

void NoteReview::Tab::paintButton(Graphics& g, bool over, bool down) {
    const auto ink = index == 0 ? palette.periwinkle : index == 2 ? palette.master : palette.text;
    const auto area = getLocalBounds();
    if (transferTab) {
        g.fillAll(over || down ? palette.raisedSurface : palette.rulerSurface);
        g.setColour(palette.border);
        if (index != 0) {
            g.fillRect(area.withWidth(1).reduced(0, 8));
        }
    } else if (historyTab) {
        const auto tint = index == 0 ? palette.copper : palette.master;
        const bool active = isEnabled() && getToggleState();
        if (isEnabled()) {
            g.setColour(active ? tint : over || down ? palette.areaSelection : palette.rulerSurface);
            g.fillRoundedRectangle(area.reduced(1).toFloat(), area.getHeight() * .5f);
        }
        auto text = area;
        if (legend && !isEnabled()) {
            const auto sample = text.removeFromLeft(25).withSizeKeepingCentre(17, 9).toFloat();
            if (index == 0) {
                ghostNote(g, sample, tint);
            } else {
                PianoRollNote { sample }.fill(g, tint);
            }
        }
        g.setColour(active ? palette.inkOn(tint) : legend ? palette.text : tint);
        g.setFont(Theme::boldFont(14.f));
        g.drawText(getButtonText(), text, Justification::centred);
        return;
    } else {
        g.fillAll(getToggleState() ? palette.areaSelection : over || down ? palette.rulerSurface : palette.surface);
        if (getToggleState()) {
            g.setColour(ink);
            g.fillRect(area.withHeight(3).withBottomY(area.getBottom()));
        }
    }
    constexpr int markWidth = 22;
    constexpr int gap = 10;
    const int iconWidth = index == 1 ? markWidth + 6 : markWidth;
    const float height = transferTab ? 16.f : 21.f;
    g.setFont(transferTab && !getToggleState() ? Font(FontOptions(height)) : Theme::boldFont(height));
    auto label = area.reduced(14, 0);
    const int textWidth = GlyphArrangement::getStringWidthInt(g.getCurrentFont(), getButtonText());
    const int width = jmin(label.getWidth(), iconWidth + gap + textWidth);
    label = label.withSizeKeepingCentre(width, 28);
    paintComparisonMark(g, palette, label.removeFromLeft(iconWidth).getCentre(), index, markWidth);
    label.removeFromLeft(gap);
    g.setColour(ink);
    g.drawText(getButtonText(), label, Justification::centredLeft);
}

NoteReview::NoteReview(const Theme& theme, int version, const String& active, const String& source,
        std::vector<NoteComparison> changes) :
        scoreRevision(version)
    ,   palette(theme)
    ,   patterns(std::move(changes))
    ,   current(theme, 0, active)
    ,   overlay(theme, 1, "Overlay")
    ,   incoming(theme, 2, "New  " + source) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    for (auto* tab : { &current, &overlay, &incoming }) {
        addAndMakeVisible(tab);
        tab->setWantsKeyboardFocus(false);
        tab->onClick = [this, tab] { selectView(tab->index); };
    }
    for (auto* button : std::initializer_list<TextButton*> { &done, &previous, &next }) {
        addAndMakeVisible(button);
        button->setWantsKeyboardFocus(false);
    }
    previous.setTooltip("Previous passage\t[");
    next.setTooltip("Next passage\t]");
    done.onClick = [this] { close(); };
    previous.onClick = [this] { showPassage(passage - 1); };
    next.onClick = [this] { showPassage(passage + 1); };
    list.setColour(ListBox::backgroundColourId, Colours::transparentBlack);
    list.setRowHeight(50);
    list.setModel(this);
    addAndMakeVisible(list);
    if (!patterns.empty()) {
        list.selectRow(0);
    }
    selectView(1);
}

NoteReview::~NoteReview() {
    if (history) {
        history->auditionChanged = {};
    }
    transfer.reset();
    list.setModel(nullptr);
}

bool NoteReview::transferring() const {
    return transfer && transfer->isVisible();
}

void NoteReview::enableRetrieval(EditHistory::Reader reader, EditHistory::Audition audition,
        std::function<void(String)> notice, var saved, String label) {
    read = std::move(reader);
    listen = std::move(audition);
    notify = std::move(notice);
    savedPoint = saved;
    savedLabel = label;
    addChildComponent(retrieve);
    retrieve.setWantsKeyboardFocus(false);
    retrieve.onClick = [this] { retrieveNotes(); };
    resized();
}

bool NoteReview::retrieveBefore() const {
    if (!history || !notes().hasClip(true)) {
        return false;
    }
    return !notes().hasClip(false) || (view == 0 ? !history->target(true).current : history->target(false).current);
}

void NoteReview::updateRetrieval() {
    const bool first = read && showingNotes() && retrieveBefore();
    const bool available = read && showingNotes() && notes().hasClip(first);
    if (history) {
        history->retrieveNotes = {};
        if (available && !history->target(first).current) {
            history->retrieveNotes = [this] { retrieveNotes(); };
        }
    } else {
        retrieve.setVisible(available);
        retrieve.setTooltip("Retrieve notes from " + savedLabel);
    }
}

void NoteReview::retrieveNotes() {
    if (history) {
        history->stopListening();
    }
    transfer = MidiTransferView::open(*this);
    if (transfer) {
        transfer->setBounds(getLocalBounds());
        addAndMakeVisible(*transfer);
        if (isShowing()) {
            transfer->grabKeyboardFocus();
        }
    }
}

void NoteReview::close() {
    setVisible(false);
    if (dismissed) {
        dismissed();
    }
}

void NoteReview::visibilityChanged() {
    if (!isVisible()) {
        transfer.reset();
    }
    if (history && !isVisible()) {
        history->stopListening();
    }
}

void NoteReview::browse(HistoryTimeline timeline, EditHistory::Reader reader, EditHistory::Audition audition) {
    current.historyTab = incoming.historyTab = true;
    incoming.setButtonText("After");
    incoming.setName("After");
    incoming.setTooltip("After\t2");
    overlay.setVisible(false);
    highlightView(2);
    history = std::make_unique<EditHistory>(palette, std::move(timeline), std::move(reader),
            [this](const var& a, const var& b) {
                if (history) {
                    updateComparison(a, b);
                }
            }, std::move(audition));
    updateComparison(history->target(true).score, history->target(false).score);
    history->auditionChanged = [this] { layoutComparisonTabs(); };
    history->markerMoved = [this](bool first) { highlightView(first ? 0 : 2); };
    history->setComponentID("history");
    addAndMakeVisible(*history);
    history->usePoint = [this](EditHistory::Target target, bool branch) {
        if (usePoint) {
            usePoint(target, branch);
        }
    };
    current.toFront(false);
    incoming.toFront(false);
    done.toFront(false);
    resized();
}

void NoteReview::bindTravel(Button& back, Button& forward) {
    history->bindTravel(back, forward);
}

void NoteReview::refreshHistory(int version, HistoryTimeline timeline) {
    transfer.reset();
    scoreRevision = version;
    highlightView(incoming.index);
    history->refresh(std::move(timeline));
    resized();
}

void NoteReview::updateComparison(const var& a, const var& b) {
    hints.clear();
    hovered = {};
    setTooltip({});
    list.deselectAllRows();
    selectedRow = 0;
    passage = 0;
    const bool available = a.isObject() && b.isObject();
    emptyMessage = !available ? "Score unavailable" : a.getDynamicObject() == b.getDynamicObject()
            ? "No edits yet" : "No net change in the compared controls or notes";
    settings = available ? HistoryChange::parameters(history->target(false).point.plugin) : std::vector<HistoryChange>();
    patterns.clear();
    if (settings.empty()) {
        settings = HistoryChange::compare(a, b);
        if (available) {
            patterns = NoteComparison::compare(a, b);
        }
    }
    list.setRowHeight(32);
    list.updateContent();
    if (getNumRows() > 0) {
        list.selectRow(0);
    } else {
        previous.setVisible(false);
        next.setVisible(false);
    }
    resized();
    repaint();
}

void NoteReview::selectView(int index) {
    highlightView(index);
    if (history) {
        history->selectSide(index == 0);
    }
}

void NoteReview::highlightView(int index) {
    view = index;
    updateRetrieval();
    for (auto* tab : { &current, &overlay, &incoming }) {
        tab->setToggleState(view == tab->index, dontSendNotification);
    }
    repaint();
}

void NoteReview::showPassage(int index) {
    if (!showingNotes()) {
        previous.setVisible(false);
        next.setVisible(false);
        repaint();
        return;
    }
    const auto count = (int) notes().passages.size();
    passage = jlimit(0, count - 1, index);
    previous.setEnabled(passage > 0);
    next.setEnabled(passage + 1 < count);
    previous.setVisible(count > 1);
    next.setVisible(count > 1);
    repaint();
}

bool NoteReview::keyPressed(const KeyPress& key) {
    if (transferring()) {
        return transfer->keyPressed(key);
    }
    const int code = key.getKeyCode();
    if (key == KeyPress::escapeKey && !transferRoll) {
        close();
    } else if (history && history->keyPressed(key)) {
        return true;
    } else if (!key.getModifiers().isAnyModifierKeyDown() && code >= '1' && code <= (history ? '2' : '3')) {
        selectView(history && code == '2' ? incoming.index : code - '1');
    } else if (key == KeyPress('[') || key == KeyPress(']')) {
        showPassage(passage + (code == '[' ? -1 : 1));
    } else {
        return false;
    }
    return true;
}

int NoteReview::getNumRows() {
    return (int) (settings.size() + patterns.size());
}

bool NoteReview::showingNotes() const {
    return isPositiveAndBelow(selectedRow - (int) settings.size(), (int) patterns.size());
}

const NoteComparison& NoteReview::notes() const {
    return patterns[selectedRow - settings.size()];
}

void NoteReview::selectedRowsChanged(int row) {
    if (isPositiveAndBelow(row, getNumRows())) {
        selectedRow = row;
        hints.clear();
        hovered = {};
        setTooltip({});
        cursor = -1.f;
        showPassage(0);
        resized();
    }
}

String NoteReview::getTooltipForRow(int row) {
    if (!isPositiveAndBelow(row, getNumRows())) {
        return {};
    }
    if (row < (int) settings.size()) {
        const auto& item = settings[row];
        if (row == selectedRow) {
            return {};
        }
        return item.subject + "  " + item.before.text + String::fromUTF8(" → ") + item.after.text;
    }
    const auto& item = patterns[row - settings.size()];
    if (history && row != selectedRow && item.track != item.pattern) {
        return item.track;
    }
    const int count = item.placements.size();
    return count > 1 ? String(count) + " linked clips" : String();
}

void NoteReview::paintListBoxItem(int row, Graphics& g, int width, int height, bool selected) {
    if (!isPositiveAndBelow(row, getNumRows())) {
        return;
    }
    auto area = Area(0, 0, width, height);
    const bool control = row < (int) settings.size();
    const auto& label = control ? settings[row].label : patterns[row - settings.size()].pattern;
    if (history) {
        area.reduce(6, 2);
        if (selected) {
            g.setColour(palette.surface.interpolatedWith(palette.areaSelection, .68f));
            g.fillRoundedRectangle(area.toFloat(), 5.f);
            g.setColour(palette.copper);
            g.fillRoundedRectangle(area.reduced(0, 5).withWidth(3).toFloat(), 1.5f);
        }
        area.reduce(10, 2);
        g.setColour(palette.text);
        g.setFont(FontOptions(14.f));
        g.drawText(label, area, Justification::centredLeft);
        return;
    }
    if (selected) {
        g.fillAll(palette.areaSelection);
        g.setColour(palette.copper);
        g.fillRect(area.removeFromLeft(3));
    }
    g.setColour(palette.border);
    g.fillRect(area.removeFromBottom(1));
    area.reduce(12, 5);
    g.setFont(Theme::boldFont(15.f));
    g.setColour(palette.text);
    g.drawText(patterns[row].track, area.removeFromTop(21), Justification::centredLeft);
    g.setFont(FontOptions(13.f));
    g.setColour(selected ? palette.text : palette.mutedText);
    g.drawText("Clip  " + label, area, Justification::centredLeft);
}

void NoteReview::resized() {
    auto area = getLocalBounds();
    if (transfer) {
        transfer->setBounds(area);
    }
    title = {};
    sidebar = {};
    updateRetrieval();
    if (history) {
        history->setBounds(area);
        done.setBounds(getWidth() - 42, 5, 30, 28);
        area = history->details();
        if (getNumRows() > 1) {
            sidebar = area.removeFromLeft(jlimit(150, 220, area.getWidth() / 3));
        }
        list.setBounds(sidebar);
    } else {
        if (!transferRoll) {
            sidebar = area.removeFromLeft(jlimit(220, 336, getWidth() / 4));
            title = sidebar.withHeight(44).reduced(12, 0);
            done.setBounds(title.removeFromRight(30).reduced(0, 8));
        }
        if (retrieve.isVisible()) {
            const int width = jmin(86, title.getWidth() - 70);
            retrieve.setBounds(title.removeFromRight(width).withSizeKeepingCentre(width, 26));
        }
        const int tabHeight = transferRoll ? 36 : 44;
        auto tabs = area.removeFromTop(tabHeight);
        const int width = tabs.getWidth() / 3;
        current.setBounds(tabs.removeFromLeft(width));
        overlay.setBounds(tabs.removeFromLeft(width));
        incoming.setBounds(tabs);
        list.setBounds(sidebar.withTrimmedTop(tabHeight));
    }
    list.setVisible(!sidebar.isEmpty());
    comparison = area;
    if (history && !showingNotes()) {
        const bool curve = getNumRows() && settings[selectedRow].display == HistoryChange::Display::Automation;
        comparison = comparison.withSizeKeepingCentre(curve ? area.getWidth() : jmin(380, area.getWidth()),
                jmin(curve ? 194 : 156, area.getHeight()));
        comparison.removeFromTop(30);
    }
    area = area.withTrimmedRight(14).reduced(0, 8);
    overview = {};
    if ((!history && !transferRoll) || next.isVisible()) {
        auto nav = area.removeFromTop(26);
        const auto full = nav;
        next.setBounds(nav.removeFromRight(28));
        counter = nav.removeFromRight(106);
        previous.setBounds(nav.removeFromRight(28));
        overview = (next.isVisible() ? nav.withTrimmedRight(12) : full).withTrimmedLeft(PianoRollGrid::keyboardWidth).reduced(0, 3);
    }
    grid = area.withTrimmedLeft(PianoRollGrid::keyboardWidth).withTrimmedTop(24).withTrimmedBottom(transferRoll ? 26 : 4);
    if (history) {
        layoutComparisonTabs();
    }
}

NoteReview::Area NoteReview::interval(const Passage& page) const {
    const double unit = (double) overview.getWidth() / notes().bars;
    const int width = jlimit(4, jmax(4, overview.getWidth()), roundToInt(unit * page.changedBars.getLength()));
    const int x = jmin(overview.getRight() - width, overview.getX() + roundToInt(page.changedBars.getStart() * unit));
    return overview.withX(x).withWidth(width);
}

void NoteReview::mouseDown(const MouseEvent& event) {
    if (transferRoll && view == 1 && transferRoll->choose(event.getPosition())) {
        return;
    }
    if (showingNotes() && overview.contains(event.getPosition())) {
        const auto& pages = notes().passages;
        const auto distance = [&](int index) {
            const auto bounds = interval(pages[index]);
            return std::abs(event.x - jlimit(bounds.getX(), bounds.getRight() - 1, event.x));
        };
        int nearest = 0;
        for (int i = 1; i < (int) pages.size(); ++i) {
            if (distance(i) < distance(nearest)) {
                nearest = i;
            }
        }
        showPassage(nearest);
    }
}

void NoteReview::mouseMove(const MouseEvent& event) {
    hovered = {};
    if (transferRoll && view == 1) {
        const auto tip = transferRoll->hint(event.getPosition(), hovered);
        if (tip.isNotEmpty()) {
            setTooltip(tip);
            return;
        }
    }
    for (const auto& [bounds, text, contour] : hints) {
        if (bounds.contains(event.getPosition()) && (contour.isEmpty() || contour.contains(event.position))) {
            hovered = bounds;
            setTooltip(text);
            return;
        }
    }
    if (overview.contains(event.getPosition())) {
        hovered = overview;
        setTooltip("Jump to a changed passage");
    } else if (history && showingNotes() && comparison.contains(event.getPosition()) && event.y < grid.getY()) {
        hovered = grid.withY(grid.getY() - 24).withHeight(24);
        setTooltip(getTooltipForRow(selectedRow));
    } else {
        setTooltip({});
    }
}

void NoteReview::setPlaybackPosition(double beat) {
    if (transferring()) {
        transfer->setPlaybackPosition(beat);
        return;
    }
    float x = -1.f;
    if (showingNotes() && ((history && history->listening()) || (transferRoll && transferRoll->sounding()))) {
        const auto& change = notes();
        const auto& page = change.passages[passage];
        const double local = change.patternBeat(beat, history && history->listeningBefore()) - 4. * page.firstBar;
        const int beats = 4 * (page.lastBar - page.firstBar + 1);
        if (local >= 0. && local < beats) {
            x = grid.getX() + (float) (local * grid.getWidth() / beats);
        }
    }
    if (x != cursor) {
        for (auto at : { cursor, x }) {
            if (at >= 0.f) {
                repaint(Amaranth::PlaybackCursor::bounds(at, grid.getHeight() + 16).withY(grid.getY() - 16));
            }
        }
        cursor = x;
    }
}

void NoteReview::layoutComparisonTabs() {
    const bool roll = showingNotes();
    const int centre = comparison.getCentreX();
    const int offset = comparison.getWidth() / 4;
    const int top = roll ? grid.getY() - 28 : comparison.getY() - 28;
    for (auto* tab : { &current, &incoming }) {
        const bool first = tab == &current;
        const int x = roll ? grid.getRight() - (first ? 156 : 78) : centre + (first ? -offset : offset) - 39;
        tab->legend = roll;
        tab->setBounds(x, top, 78, 26);
        tab->setEnabled(history->auditionEnabled());
        tab->setTooltip(tab->isEnabled() ? (first ? "Audition before\t1" : "Audition after\t2") : "");
        tab->setVisible(getNumRows() > 0 || history->auditionEnabled());
        tab->repaint();
    }
}

void NoteReview::paintDetails(Graphics& g) {
    const auto& point = history->target(false).point;
    String name = point.label;
    if (point.plugin.isObject()) {
        name = point.subject + String::fromUTF8("  ›  ") + (settings.empty() ? point.label : settings[selectedRow].label);
        const int shown = point.plugin["parameters"].size();
        if ((int) point.plugin["count"] > shown) {
            name += "  (first " + String(shown) + " of " + point.plugin["count"].toString() + ")";
        }
    } else if (selectedRow < (int) settings.size()) {
        const auto& item = settings[selectedRow];
        name = point.kind.isNotEmpty() && point.subject.isNotEmpty() && getNumRows() == 1
                ? point.kind + " " + point.subject : item.subject + String::fromUTF8("  ›  ") + item.label;
    } else if (showingNotes()) {
        name = "Clip " + notes().pattern;
        if (notes().track != notes().pattern) {
            name = notes().track + String::fromUTF8("  ›  ") + name;
        }
    }
    history->paintSubject(g, name);
}

void NoteReview::paint(Graphics& g) {
    g.fillAll(palette.canvasBackground);
    g.setColour(palette.surface);
    g.fillRect(sidebar);
    if (history) {
        paintDetails(g);
    } else if (!title.isEmpty()) {
        g.setFont(Theme::boldFont(15.f));
        g.setColour(palette.text);
        g.drawText(read ? "Changes" : "Note changes", title, Justification::centredLeft);
    }
    const auto body = comparison;
    if (selectedRow < (int) settings.size()) {
        settings[selectedRow].paint(g, palette, body);
        return;
    }
    if (!showingNotes()) {
        g.setColour(palette.mutedText);
        const auto fork = history ? history->forkDescription() : String();
        g.drawFittedText(fork.isEmpty() ? emptyMessage : fork, body.reduced(12, 0), Justification::centred, 2);
        return;
    }
    const auto& pages = notes().passages;
    const auto& page = pages[passage];
    g.setFont(FontOptions(13.f));
    if (pages.size() > 1) {
        g.setColour(palette.text);
        g.drawText(String(passage + 1) + " of " + String(pages.size()), counter, Justification::centred);
    }
    if (!overview.isEmpty()) {
        g.setColour(palette.rulerSurface);
        g.fillRect(overview);
        g.setColour(palette.mutedText);
        for (const auto& part : pages) {
            g.fillRect(interval(part).reduced(0, 6));
        }
        g.setColour(palette.copper);
        g.fillRect(interval(page).reduced(0, 4));
        g.setColour(palette.text);
        g.drawRect(interval(page));
    }
    if (transferRoll) {
        transferRoll->beginPage();
    }
    paintGrid(g, page);
    if (transferRoll && view == 1) {
        transferRoll->paintChecks(g, grid);
    }
    if (cursor >= 0.f && ((history && history->listening()) || (transferRoll && transferRoll->sounding()))) {
        g.setColour(palette.text);
        Amaranth::PlaybackCursor::paint(g, cursor, (float) grid.getY() - 15.f, (float) grid.getBottom(), 15.f);
    }
}

static bool overlapsOtherSide(const NoteComparison::Mark& mark, const NoteComparison::Passage& page) {
    const auto other = mark.side == Side::Current ? Side::Incoming : Side::Current;
    return std::any_of(page.marks.begin(), page.marks.end(), [&](const auto& candidate) {
        return candidate.side == other && candidate.pitch == mark.pitch
                && candidate.beat < mark.beat + mark.duration && mark.beat < candidate.beat + candidate.duration;
    });
}

static void paintNote(Graphics& g, const Theme& palette, const NoteComparison::Mark& mark,
        Rectangle<float> box, bool muted, bool history) {
    const PianoRollNote note { box };
    const bool current = mark.side == Side::Current;
    const bool shared = mark.side == Side::Shared;
    const auto colour = current ? (history ? palette.copper : palette.periwinkle)
                                : shared ? palette.mutedText : palette.master;
    if (muted) {
        note.fill(g, colour.withAlpha(.2f));
        return;
    }
    if (current && history) {
        ghostNote(g, box, colour);
    } else if (current) {
        note.fill(g, colour.withAlpha(.12f));
        note.outline(g, colour, 1.25f);
    } else {
        note.fill(g, colour.withAlpha(shared ? .77f : .9f));
        if (box.getHeight() >= 4.f) {
            if (palette.mesa) {
                note.outline(g, palette.text.withAlpha(.8f), 1.f);
            } else {
                note.paintEdge(g, palette);
            }
        }
    }
    const auto ink = current ? colour : palette.inkOn(colour);
    if (mark.velocityChanged && box.getHeight() >= PianoRollNote::minimumLabelHeight && box.getWidth() >= 24.f) {
        g.setFont(Theme::boldFont(jmin(12.f, box.getHeight() + 1.f)));
        g.setColour(ink);
        g.drawText(String(mark.velocity), box, Justification::centred);
    } else {
        note.paintPitchLabel(g, mark.pitch, ink);
    }
}

static void paintCurve(Graphics& g, const Theme& palette, Side side, const Path& ribbon) {
    if (side == Side::Current) {
        ghostNote(g, ribbon, palette.copper);
        return;
    }
    g.setColour(side == Side::Shared ? palette.mutedText.withAlpha(.77f) : palette.master);
    g.fillPath(ribbon);
    g.setColour(palette.mesa ? palette.text.withAlpha(.8f) : palette.canvasBackground);
    g.strokePath(ribbon, PathStrokeType(1.f, PathStrokeType::curved));
}

void NoteReview::paintGrid(Graphics& g, const Passage& page) {
    // Keep the axes fixed across all three views, including entirely added or removed passages.
    SortedSet<int> changed;
    int lowest = 127, highest = 0;
    for (const auto& mark : page.marks) {
        lowest = jmin(lowest, mark.pitch);
        highest = jmax(highest, mark.pitch);
        if (history && !mark.expression.empty()) {
            const auto offsets = NoteTools::pitchOffsets(mark.expression);
            lowest = jmin(lowest, mark.pitch + (int) std::floor(offsets.getStart()));
            highest = jmax(highest, mark.pitch + (int) std::ceil(offsets.getEnd()));
        }
        // A move and a pitch decision can combine across distant passages.
        if (transferRoll && mark.otherPitch >= 0) {
            lowest = jmin(lowest, mark.otherPitch);
            highest = jmax(highest, mark.otherPitch);
        }
        if (mark.side != Side::Shared) {
            changed.add((int) (mark.beat / 4.));
        }
    }
    const int span = jlimit(12, 128, roundToInt(grid.getHeight() / PianoRollGrid::maximumRowHeight));
    const auto pitches = Amaranth::MidiPatternMiniMap::pitchRange(lowest, highest, span, 1);
    const PianoRollGrid roll { grid.toFloat(), pitches };
    Amaranth::MidiEditorPalette neutral = palette;
    neutral.pitches.reset();
    roll.paint(g, neutral, keyPainter);
    g.setFont(FontOptions(12.f));
    const int beats = 4 * (page.lastBar - page.firstBar + 1);
    const float unit = (float) grid.getWidth() / beats;
    for (int beat = 0; beat < beats; ++beat) {
        const int x = grid.getX() + roundToInt(beat * unit);
        g.setColour(beat % 4 ? palette.border.withAlpha(.45f) : palette.strongBorder);
        g.drawVerticalLine(x, (float) grid.getY(), (float) grid.getBottom());
        if (beat % 4 == 0) {
            const auto bar = page.firstBar + beat / 4;
            if (changed.contains(bar)) {
                g.setColour(palette.copper);
                g.fillRect(x, grid.getY() - 2, roundToInt(unit * 4.f), 2);
            }
            if (history && x + 26 > current.getX()) {
                continue;
            }
            g.setColour(palette.text);
            g.drawText(String(bar + 1), x + 4, grid.getY() - 21, 60, 20, Justification::centredLeft);
        }
    }
    hints.clear();
    Graphics::ScopedSaveState notes(g);
    g.reduceClipRegion(grid);
    const int display = history ? 1 : view;
    // Paint ghosts last so a small bend remains visible where the contours coincide.
    for (auto side : { Side::Shared, history ? Side::Incoming : Side::Current, history ? Side::Current : Side::Incoming }) {
        if ((display == 0 && side == Side::Incoming) || (!transferRoll && display == 2 && side == Side::Current)) {
            continue;
        }
        for (auto mark : page.marks) {
            if (mark.side != side || (transferRoll && !transferRoll->display(mark, view))) {
                continue;
            }
            auto lane = roll.pitchRow(mark.pitch);
            const bool curve = history && (mark.pitchCurveChanged || (!mark.expression.empty() && !mark.velocityChanged));
            if (!curve && display == 1 && side != Side::Shared && overlapsOtherSide(mark, page)) {
                const auto half = lane.getHeight() * .5f;
                lane = side == Side::Current ? lane.withTrimmedBottom(half) : lane.withTrimmedTop(half);
            }
            const auto left = grid.getX() + (float) (mark.beat - 4. * page.firstBar) * unit;
            const auto width = jmax(3.f, (float) mark.duration * unit - 1.f);
            const auto row = lane.withX(left).withWidth(width);
            const auto pitch = MidiMessage::getMidiNoteName(mark.pitch, true, true, 3);
            const auto text = pitch + "   Velocity " + String(mark.velocity)
                    + "   Length " + String(mark.duration, 3) + " beats";
            if (curve) {
                auto contour = NoteTools::pitchRibbon(mark.expression, row);
                paintCurve(g, palette, side, contour);
                const auto bounds = contour.getBounds().getSmallestIntegerContainer().getIntersection(grid);
                hints.push_back({ bounds, text, std::move(contour) });
                continue;
            }
            const auto box = row.reduced(0.f, jmin(1.5f, lane.getHeight() * .075f)).getIntersection(roll.grid);
            if (box.isEmpty()) {
                continue;
            }
            const bool selectable = transferRoll && view == 1 && side != Side::Shared;
            if (selectable) {
                transferRoll->addHit(mark, box.getSmallestIntegerContainer());
            }
            paintNote(g, palette, mark, box, selectable && transferRoll->muted(mark), history != nullptr);
            hints.push_back({ box.getSmallestIntegerContainer(), text, {} });
        }
    }
}

}
