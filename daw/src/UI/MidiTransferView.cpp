#include <algorithm>

#include "UI/MidiTransferView.h"

namespace Daw {

using namespace juce;
using Side = NoteComparison::Side;

namespace {

struct Lane {
    var track, clip;
};

Lane laneOf(const var& score, const String& id) {
    for (int t = 0; t < score["children"].size(); ++t) {
        const auto& track = score["children"][t];
        for (int c = 0; c < track["children"].size(); ++c) {
            const auto& clip = track["children"][c];
            if (clip["id"].toString() == id && clip["notes"].isArray()) {
                return { track, clip };
            }
        }
    }
    return {};
}

String describeChoice(const String& field, const var& value) {
    if (field == "note" && value.isVoid()) {
        return "Delete";
    }
    if (field == "pitch" || field == "note") {
        return MidiMessage::getMidiNoteName(field == "pitch" ? (int) value : (int) value["pitch"], true, true, 3);
    }
    return (field == "velocity" ? "Vel " : field == "duration" ? "Length " : "Beat ") + value.toString();
}

}

std::unique_ptr<MidiTransferView> MidiTransferView::open(NoteReview& browser) {
    const var live = browser.read(object({ { "type", "inspectProject" } }))["project"];
    if (!live.isObject()) {
        return {};
    }
    const String active = live.getProperty("variation", "Main");
    const auto id = browser.notes().placements[0];
    auto lane = laneOf(live, id);
    const bool copy = !lane.clip.isObject();
    var from, to = browser.savedPoint, score;
    String label = browser.savedLabel;
    if (browser.history) {
        const auto target = browser.history->target(browser.retrieveBefore());
        const auto base = browser.history->target(!target.first);
        to = target.point.request();
        score = target.score;
        label = target.point.label;
        if (browser.notes().hasClip(base.first)) {
            from = base.point.request();
        }
    } else if (copy) {
        score = browser.read(object({ { "type", "inspectScore" }, { "revisionId", to["revisionId"] } }));
    }

    auto request = object({ { "type", "previewMidiTransfer" }, { "clipId", id }, { "to", to } });
    auto* command = request.getDynamicObject();
    if (copy) {
        lane = laneOf(score, id);
        command->setProperty("mode", "copy");
    } else if (from.isObject()) {
        command->setProperty("from", from);
    } else if (browser.history || to["variation"].toString() == active) {
        command->setProperty("mode", "restore");
        command->setProperty("wholePattern", true);
    }
    auto initial = request.clone();
    initial.getDynamicObject()->setProperty("includeAlternatives", true);
    auto preview = browser.read(initial);
    if (!preview.isObject() || !lane.clip.isObject()) {
        return {};
    }
    auto pattern = NoteComparison::comparePattern(lane.track, lane.clip, preview.getProperty("alternatives", preview["notes"]),
            preview["placements"], copy);
    if (pattern.passages.empty()) {
        browser.notify("No notes to retrieve");
        return {};
    }
    String links;
    if (preview["placements"].size() > 1) {
        const auto info = HistoryChange::linkedClips(lane.track, lane.clip);
        links = info.text + "   " + info.detail;
    }
    return std::unique_ptr<MidiTransferView>(new MidiTransferView(browser, request, preview, label, active,
            std::move(pattern), links));
}

MidiTransferView::MidiTransferView(NoteReview& parent, var command, var preview, String label, String active,
        NoteComparison pattern, String links) :
        browser(parent)
    ,   palette(parent.palette)
    ,   request(command)
    ,   source(label)
    ,   destination(active)
    ,   roll(palette, parent.revision(), active, "Result", { std::move(pattern) }) {
    setName("MIDI transfer");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    roll.transferRoll = this;
    roll.incoming.setButtonText("Result");
    roll.incoming.setName("Result");
    roll.incoming.setTooltip("Result\t3");
    roll.done.setVisible(false);
    roll.current.transferTab = roll.overlay.transferTab = roll.incoming.transferTab = true;
    addAndMakeVisible(roll);
    for (const auto& page : roll.notes().passages) {
        for (const auto& mark : page.marks) {
            if (mark.side != Side::Shared) {
                events.insert(mark.id);
            }
            if (mark.side == Side::Incoming) {
                incomingBeats.emplace(mark.id, mark.beat);
            }
        }
    }
    for (const auto& item : *preview["conflicts"].getArray()) {
        conflicts.push_back({ item["eventId"], item["field"], item["current"], item["incoming"], {} });
    }
    for (auto* button : std::initializer_list<TextButton*> { &all, &none, &reset, &commit, &keep, &take,
            &earlier, &later, &headphones, &close }) {
        addAndMakeVisible(button);
        button->setWantsKeyboardFocus(false);
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    if (links.isNotEmpty()) {
        link.setTooltip(links);
        link.setName(links);
        addAndMakeVisible(link);
    }
    commit.setTooltip(links.isEmpty() ? "Apply selected notes" : "Apply to all linked clips\t" + links);
    all.onClick = [this] { selectAll(true); };
    none.onClick = [this] { selectAll(false); };
    reset.onClick = [this] {
        for (auto& item : conflicts) {
            item.take.clear();
        }
        conflict = 0;
        roll.selectView(1);
        selectAll(true);
        if (!conflicts.empty()) {
            changeConflict(0);
        }
    };
    keep.onClick = [this] { resolve(false); };
    take.onClick = [this] { resolve(true); };
    earlier.onClick = [this] { changeConflict(conflict - 1); };
    later.onClick = [this] { changeConflict(conflict + 1); };
    earlier.setTooltip("Previous conflict");
    later.setTooltip("Next conflict");
    headphones.onClick = [this] { toggleAudition(); };
    headphones.setTooltip("Audition result\tA");
    close.onClick = [this] { dismiss(); };
    close.setTooltip("Back to comparison\tEsc");
    commit.onClick = [this] { apply(); };
    lookAndFeelChanged();
    showPreview(preview);
    if (!conflicts.empty()) {
        changeConflict(0);
    }
}

MidiTransferView::~MidiTransferView() {
    stop();
}

void MidiTransferView::visibilityChanged() {
    if (!isVisible()) {
        stop();
    }
}

void MidiTransferView::dismiss() {
    setVisible(false);
    if (browser.isShowing()) {
        browser.grabKeyboardFocus();
    }
}

void MidiTransferView::setPlaybackPosition(double beat) {
    roll.setPlaybackPosition(beat);
}

void MidiTransferView::stop() {
    if (headphones.getToggleState()) {
        headphones.setToggleState(false, dontSendNotification);
        listening = false;
        browser.listen({}, {});
        roll.setPlaybackPosition(-1.);
    }
}

void MidiTransferView::toggleAudition() {
    if (headphones.getToggleState()) {
        stop();
    } else if (headphones.isEnabled()) {
        headphones.setToggleState(true, dontSendNotification);
        browser.listen(object({ { "proposalId", proposal["proposalId"] } }), [safe = SafePointer<MidiTransferView>(this)](String error) {
            if (safe) {
                safe->listening = error.isEmpty();
                safe->headphones.setToggleState(safe->listening, dontSendNotification);
            }
        });
    }
}

bool MidiTransferView::keyPressed(const KeyPress& key) {
    if (key == KeyPress::escapeKey) {
        dismiss();
    } else if (key == KeyPress('A')) {
        toggleAudition();
    } else {
        return roll.keyPressed(key);
    }
    return true;
}

void MidiTransferView::apply() {
    stop();
    if (commit.isEnabled()) {
        const auto response = browser.read(object({ { "type", "applyMidiTransfer" }, { "proposalId", proposal["proposalId"] },
                { "includeLinked", proposal["placements"].size() > 1 } }));
        if (response.isObject()) {
            dismiss();
        } else {
            commit.setEnabled(false);
            headphones.setEnabled(false);
        }
    }
}

void MidiTransferView::selectAll(bool include) {
    selected.clear();
    if (include) {
        selected = events;
    }
    update();
}

void MidiTransferView::changeConflict(int index) {
    conflict = (index + (int) conflicts.size()) % (int) conflicts.size();
    const auto& pages = roll.notes().passages;
    for (int i = 0; i < (int) pages.size(); ++i) {
        for (const auto& mark : pages[i].marks) {
            if (mark.id == conflicts[conflict].id) {
                roll.showPassage(i);
                updateControls();
                return;
            }
        }
    }
}

int MidiTransferView::conflictFor(const String& id) const {
    const auto it = byEvent.find(id);
    return it == byEvent.end() ? -1 : it->second;
}

void MidiTransferView::resolve(bool incoming) {
    auto& item = conflicts[conflict];
    item.take = incoming ? "incoming" : "current";
    selected.insert(item.id);
    update();
    for (int i = 1; i < (int) conflicts.size(); ++i) {
        const auto index = (conflict + i) % (int) conflicts.size();
        if (conflicts[index].take.isEmpty() && selected.count(conflicts[index].id)) {
            changeConflict(index);
            break;
        }
    }
}

void MidiTransferView::update() {
    stop();
    if (selected.empty()) {
        showPreview({});
        return;
    }
    auto command = request.clone();
    Array<var> ids, decisions;
    for (const auto& id : selected) {
        ids.add(id);
    }
    command.getDynamicObject()->setProperty("eventIds", ids);
    for (const auto& item : conflicts) {
        if (selected.count(item.id) && item.take.isNotEmpty()) {
            decisions.add(object({ { "eventId", item.id }, { "field", item.field }, { "take", item.take } }));
        }
    }
    command.getDynamicObject()->setProperty("resolutions", decisions);
    showPreview(browser.read(command));
}

void MidiTransferView::showPreview(var preview) {
    proposal = preview;
    accepted.clear();
    result.clear();
    if (proposal.isObject()) {
        for (const auto& change : *proposal["accepted"].getArray()) {
            accepted.insert(change["eventId"]);
        }
        for (const auto& note : *proposal["notes"].getArray()) {
            result.emplace(note["eventId"], note);
        }
        // Keeping one field can leave other changes on the same note.
        selected = accepted;
        for (const auto& item : *proposal["conflicts"].getArray()) {
            if (!item.hasProperty("take")) {
                selected.insert(item["eventId"]);
            }
        }
    }
    byEvent.clear();
    for (int i = (int) conflicts.size(); --i >= 0;) {
        auto& item = conflicts[i];
        if (!selected.count(item.id)) {
            item.take.clear();
        }
        if (item.take.isEmpty() || !byEvent.count(item.id)) {
            byEvent[item.id] = i;
        }
    }
    updateControls();
}

void MidiTransferView::updateControls() {
    const bool ready = proposal.hasProperty("proposalId");
    commit.setEnabled(ready);
    headphones.setEnabled(ready);
    all.setEnabled(selected.size() < events.size());
    none.setEnabled(!selected.empty());
    keep.setVisible(!conflicts.empty());
    take.setVisible(!conflicts.empty());
    earlier.setVisible(conflicts.size() > 1);
    later.setVisible(conflicts.size() > 1);
    if (!conflicts.empty()) {
        const auto& item = conflicts[conflict];
        const bool included = selected.count(item.id);
        const auto choice = [&](TextButton& button, String name, const var& value, bool chosen) {
            const auto title = name + String::fromUTF8(" · ") + describeChoice(item.field, value);
            button.setButtonText(title);
            const auto detail = value.isObject() ? "Beat " + value["beat"].toString() + "   Length "
                    + value["duration"].toString() + "   Velocity " + value.getProperty("velocity", 100).toString() : item.field;
            button.setTooltip(title + "\t" + detail);
            button.setToggleState(chosen, dontSendNotification);
        };
        choice(keep, destination, item.current, !included || item.take == "current");
        choice(take, source, item.incoming, included && item.take == "incoming");
    }
    roll.repaint();
    repaint();
}

void MidiTransferView::beginPage() {
    hits.clear();
}

bool MidiTransferView::display(Mark& mark, int view) const {
    if (view != 2 || mark.side == Side::Shared) {
        return true;
    }
    if (!accepted.count(mark.id)) {
        if (mark.side == Side::Incoming) {
            return false;
        }
        mark.side = Side::Shared;
        return true;
    }
    const auto found = result.find(mark.id);
    if (found == result.end()) {
        return false;
    }
    const auto& note = found->second;
    // A moved event can span two passages. Draw it only on the side with the chosen onset.
    const auto beat = incomingBeats.find(mark.id);
    const bool incoming = beat != incomingBeats.end() && std::abs(beat->second - (double) note["beat"]) < 1.e-8;
    if ((mark.side == Side::Incoming) != incoming) {
        return false;
    }
    mark.pitch = note["pitch"];
    mark.duration = note["duration"];
    mark.velocity = note.getProperty("velocity", 100);
    mark.side = Side::Incoming;
    return true;
}

void MidiTransferView::addHit(const Mark& mark, Area area) {
    hits.push_back({ area, mark.id, mark.side });
}

bool MidiTransferView::muted(const Mark& mark) const {
    const auto index = conflictFor(mark.id);
    const bool pending = index >= 0 && conflicts[index].take.isEmpty();
    if (mark.side == Side::Incoming) {
        return !selected.count(mark.id) || (!pending && !accepted.count(mark.id));
    }
    return selected.count(mark.id) && !pending && index >= 0 && conflicts[index].take == "incoming";
}

static void paintCheck(Graphics& g, const Theme& palette, Point<int> centre, bool checked, bool pending, bool partial = false) {
    const auto circle = Rectangle<float>(15.f, 15.f).withCentre(centre.toFloat());
    if (!checked) {
        g.setColour(palette.mutedText);
        g.drawEllipse(circle.reduced(.75f), 1.5f);
        return;
    }
    const auto colour = pending ? palette.copper : palette.master;
    g.setColour(colour);
    g.fillEllipse(circle);
    g.setColour(palette.inkOn(colour));
    if (pending) {
        g.setFont(FontOptions(15.f, Font::bold));
        g.drawText("?", circle, Justification::centred);
    } else if (partial) {
        g.fillRect(circle.reduced(3.f, 6.5f));
    } else {
        Path tick;
        tick.startNewSubPath(-4.f, 0.f);
        tick.lineTo(-1.f, 3.f);
        tick.lineTo(4.f, -3.f);
        g.strokePath(tick, PathStrokeType(2.f, PathStrokeType::curved, PathStrokeType::rounded),
                AffineTransform::translation((float) centre.x, (float) centre.y));
    }
}

void MidiTransferView::paintChecks(Graphics& g, Area grid) {
    std::map<String, int> centres;
    for (const auto& hit : hits) {
        centres[hit.id] = hit.bounds.getCentreX();
    }
    std::map<int, StringArray> groups;
    for (const auto& [id, x] : centres) {
        groups[x].add(id);
    }
    // Share a check for a chord. Its notes remain individually clickable.
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        auto next = std::next(it);
        while (next != groups.end() && next->first - it->first < 18) {
            it->second.addArray(next->second);
            next = groups.erase(next);
        }
        const Point<int> centre(it->first, grid.getBottom() + 13);
        const auto bounds = Area(18, 24).withCentre(centre);
        bool pending = false, checked = true, any = false;
        for (const auto& id : it->second) {
            const auto index = conflictFor(id);
            pending |= selected.count(id) && index >= 0 && conflicts[index].take.isEmpty();
            checked &= selected.count(id) != 0;
            any |= selected.count(id) != 0;
            hits.push_back({ bounds, id, Side::Shared });
            if (!conflicts.empty() && conflicts[conflict].id == id && conflicts[conflict].take.isEmpty() && selected.count(id)) {
                g.setColour(palette.copper.withAlpha(.09f));
                g.fillRect(grid.withWidth(24).withCentre({ centre.x, grid.getCentreY() }));
            }
        }
        paintCheck(g, palette, centre, any, pending, any && !checked);
    }
}

bool MidiTransferView::choose(Point<int> at) {
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        if (!it->bounds.contains(at)) {
            continue;
        }
        const auto index = conflictFor(it->id);
        if (it->side != Side::Shared && index >= 0) {
            conflict = index;
            resolve(it->side == Side::Incoming);
            return true;
        }
        const auto matches = [&](const Hit& other) {
            return it->side == Side::Shared ? other.side == Side::Shared && other.bounds == it->bounds : other.id == it->id;
        };
        const bool include = std::any_of(hits.begin(), hits.end(), [&](const Hit& hit) {
            return matches(hit) && !selected.count(hit.id);
        });
        for (const auto& hit : hits) {
            if (matches(hit)) {
                if (include) {
                    selected.insert(hit.id);
                } else {
                    selected.erase(hit.id);
                }
            }
        }
        if (index >= 0) {
            conflict = index;
        }
        update();
        return true;
    }
    return false;
}

String MidiTransferView::hint(Point<int> at, Area& hovered) const {
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        if (it->bounds.contains(at)) {
            hovered = it->bounds;
            const auto index = conflictFor(it->id);
            if (it->side != Side::Shared && index >= 0) {
                const auto& item = conflicts[index];
                const bool current = it->side == Side::Current;
                return "Choose " + (current ? destination : source) + "   "
                        + describeChoice(item.field, current ? item.current : item.incoming);
            }
            return selected.count(it->id) ? "Exclude change" : "Include change";
        }
    }
    return {};
}

void MidiTransferView::lookAndFeelChanged() {
    commit.setColour(TextButton::buttonColourId, palette.master);
    commit.setColour(TextButton::textColourOffId, palette.inkOn(palette.master));
    for (auto* button : { &keep, &take }) {
        const auto ink = button == &keep ? palette.periwinkle : palette.master;
        button->setColour(TextButton::buttonColourId, palette.rulerSurface);
        button->setColour(TextButton::textColourOffId, ink);
        button->setColour(TextButton::buttonOnColourId, ink);
        button->setColour(TextButton::textColourOnId, palette.inkOn(ink));
    }
}

void MidiTransferView::resized() {
    auto area = getLocalBounds();
    header = area.removeFromTop(38);
    const bool stacked = !conflicts.empty() && getWidth() < 700;
    footer = area.removeFromBottom(stacked ? 82 : 44);
    roll.setBounds(area);
    auto top = header.reduced(10, 5);
    close.setBounds(top.removeFromRight(30));
    headphones.setBounds(top.removeFromRight(32));
    top.removeFromLeft(12);
    const auto measure = [&](const String& label) {
        return jmin(getWidth() / 7, GlyphArrangement::getStringWidthInt(Font(FontOptions(15.f, Font::bold)), label) + 8);
    };
    trackName = top.removeFromLeft(measure(roll.notes().track));
    clipName = top.removeFromLeft(measure(roll.notes().pattern));
    link.setBounds(top.removeFromLeft(18));
    auto controls = footer;
    const auto choices = stacked ? controls.removeFromTop(38) : footer;
    auto bottom = controls.reduced(12, 8);
    all.setBounds(bottom.removeFromLeft(40));
    bottom.removeFromLeft(6);
    none.setBounds(bottom.removeFromLeft(54));
    commit.setBounds(bottom.removeFromRight(80));
    bottom.removeFromRight(8);
    reset.setBounds(bottom.removeFromRight(62));
    const int arrows = conflicts.size() > 1 ? 28 : 0;
    const int width = stacked ? 150 : jlimit(0, 150, getWidth() / 2 - 192 - arrows);
    indicator = choices.withSizeKeepingCentre(26, 28);
    const auto row = stacked ? choices.reduced(12, 5) : bottom;
    auto left = row.withRight(indicator.getX());
    auto right = row.withLeft(indicator.getRight());
    keep.setBounds(left.removeFromRight(width));
    take.setBounds(right.removeFromLeft(width));
    earlier.setBounds(left.removeFromRight(arrows));
    later.setBounds(right.removeFromLeft(arrows));
    count = (stacked || conflicts.empty() ? bottom : left).reduced(10, 0);
}

void MidiTransferView::paint(Graphics& g) {
    g.fillAll(palette.surface);
    g.setColour(palette.border);
    g.fillRect(header.withTop(header.getBottom() - 1));
    g.fillRect(footer.withHeight(1));
    g.setColour(palette.copper);
    g.fillRect(10, 11, 4, 16);
    g.setFont(FontOptions(15.f, Font::bold));
    g.setColour(palette.text);
    g.drawText(roll.notes().track, trackName, Justification::centredLeft);
    g.setColour(palette.mutedText);
    g.drawText(roll.notes().pattern, clipName, Justification::centredLeft);
    if (link.isVisible()) {
        paintClipLink(g, link.getBounds().getCentre().toFloat());
    }
    const auto title = header.withLeft(link.getRight() + 10).withRight(headphones.getX() - 12);
    const auto prefix = request["mode"].toString() == "copy" ? "Copy from " : "From ";
    const auto arrow = String::fromUTF8("  →  ");
    const auto width = [&](const String& text) { return GlyphArrangement::getStringWidthInt(g.getCurrentFont(), text) + 2; };
    const int targetWidth = jmin(title.getWidth() / 3, width(destination));
    const int tail = width(arrow) + targetWidth;
    const int total = jmin(title.getWidth(), width(prefix) + width(source) + tail);
    auto line = title.withSizeKeepingCentre(total, title.getHeight()).withCentre(header.getCentre()).constrainedWithin(title);
    g.drawText(prefix, line.removeFromLeft(width(prefix)), Justification::centredLeft);
    g.setColour(palette.master);
    g.drawText(source, line.removeFromLeft(line.getWidth() - tail), Justification::centredLeft);
    g.setColour(palette.mutedText);
    g.drawText(arrow, line.removeFromLeft(width(arrow)), Justification::centred);
    g.setColour(palette.periwinkle);
    g.drawText(destination, line, Justification::centredLeft);
    if (count.getWidth() > 106) {
        g.setFont(FontOptions(14.f));
        g.setColour(palette.mutedText);
        g.drawText(String((int) selected.size()) + " of " + String((int) events.size()) + " selected", count,
                Justification::centredLeft);
    }
    if (!conflicts.empty() && !keep.getToggleState() && !take.getToggleState()) {
        paintCheck(g, palette, indicator.getCentre(), true, true);
    }
}

}
