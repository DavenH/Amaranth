#include "UI/ConnectionPanel.h"
#include "UI/Workspace.h"
#include "UI/TrackHeader.h"
#include "Array/Buffer.h"

namespace Daw {

using namespace juce;
using C = Connection;

ConnectionPanel::Dial::Dial() {
    setSliderStyle(RotaryVerticalDrag);
    setTextBoxStyle(NoTextBox, false, 0, 0);
    setWantsKeyboardFocus(true);
    setScrollWheelEnabled(false);
    setMouseCursor(MouseCursor::UpDownResizeCursor);
}

void ConnectionPanel::Dial::paint(Graphics& g) {
    auto bounds = getLocalBounds();
    g.setFont(TrackHeader::font(14.f));
    g.setColour(theme->text);
    g.drawText(control.label, bounds.removeFromTop(20), Justification::centred);
    g.setColour(tint);
    const String value = syncTempo > 0 ? "1/" + String(C::division(getValue(), syncTempo)) + " note"
                                       : String(getValue(), control.step < 1 ? 1 : 0) + control.unit;
    g.drawText(value, bounds.removeFromBottom(20), Justification::centred);
    paintRotary(g, bounds.toFloat().getCentre(), 29, (float) valueToProportionOfLength(getValue()),
            getRotaryParameters(), theme->border, tint, theme->text, theme->raisedSurface,
            isMouseOverOrDragging() || hasKeyboardFocus(true));
}

void ConnectionPanel::Dial::mouseDown(const MouseEvent& e) {
    setMouseDragSensitivity(e.mods.isShiftDown() ? 1700 : 170);
    Slider::mouseDown(e);
}

bool ConnectionPanel::Dial::keyPressed(const KeyPress& key) {
    const int direction = key == KeyPress::upKey || key == KeyPress::rightKey ? 1
            : key == KeyPress::downKey || key == KeyPress::leftKey ? -1 : 0;
    if (!direction) {
        return Slider::keyPressed(key);
    }
    setValue(getValue() + direction * control.step, sendNotificationSync);
    return true;
}

ConnectionPanel::ConnectionPanel(Workspace& workspace) :
        owner(workspace)
    ,   palette(owner.palette) {
    setName("Channel connections");
    setComponentID("connections");
    setAlwaysOnTop(true);
    setOpaque(true);
    for (TextButton* button : { &close, &source, &tap, &advanced, &remove, &overview, &add, &previous, &next }) {
        addChildComponent(button);
    }
    addChildComponent(power);
    int i = 0;
    for (auto name : { "All", "Sidechain", "Modulation", "Send" }) {
        auto& button = filters[i];
        addChildComponent(button);
        button.setButtonText(name);
        button.onClick = [this, i] {
            filter = i;
            first = 0;
            refresh();
        };
        ++i;
    }
    for (auto& dial : dials) {
        addChildComponent(dial);
        dial.theme = &palette;
        dial.onDragStart = [this, &dial] { beginEdit(dial.control); };
        dial.onDragEnd = [this] { commit(); };
        dial.onValueChange = [this, &dial] {
            if (draft.isValid()) {
                preview(dial.getValue());
            } else {
                set(dial.control.key, dial.getValue());
            }
        };
    }
    close.onClick = [this] { setVisible(false); };
    power.onClick = [this] {
        owner.send(object({ { "type", "bypassEffect" }, { "trackId", slot.getParent()["id"] },
                { "slotId", slot["id"] }, { "bypass", !(bool) slot["bypass"] } }));
    };
    overview.onClick = [this] { open(); };
    remove.onClick = [this] {
        owner.send(object({ { "type", "removeEffect" }, { "trackId", slot.getParent()["id"] }, { "slotId", slot["id"] } }));
    };
    source.onClick = [this] {
        owner.pickSource(slot, getPosition() + source.getBounds().getBottomLeft());
    };
    tap.onClick = [this] { set("post", !(bool) slot["post"]); };
    advanced.onClick = [this] { showAdvanced(); };
    add.onClick = [this] { showAdd(); };
    previous.onClick = [this] {
        first -= page;
        refresh();
    };
    next.onClick = [this] {
        first += page;
        refresh();
    };
}

void ConnectionPanel::open(Tree effect) {
    slot = effect;
    cursor = first = filter = 0;
    history.fill({});
    hovered = -1;
    const bool place = !isVisible();
    setVisible(true);
    refresh();
    if (place) {
        setTopLeftPosition(owner.laneStart() + 18, jmax(50, (owner.getHeight() - getHeight()) / 2));
    }
    constrain();
    toFront(false);
}

void ConnectionPanel::constrain() {
    if (isVisible()) {
        setBounds(getBounds().constrainedWithin(owner.getLocalBounds().reduced(6)));
    }
}

void ConnectionPanel::refresh() {
    if (!isVisible()) {
        return;
    }
    if (slot.isValid() && !slot.isAChildOf(owner.session.project())) {
        setVisible(false);
        return;
    }
    if (draft.isValid()) {
        return;
    }
    for (auto* child : getChildren()) {
        child->setVisible(false);
        child->setColour(TextButton::buttonColourId, palette.raisedSurface);
    }
    if (slot.isValid()) {
        layoutEditor();
        startTimerHz(30);
    } else {
        stopTimer();
        layoutList();
    }
    close.setBounds(getWidth() - 36, 6, 28, 28);
    close.setVisible(true);
    constrain();
    repaint();
}

void ConnectionPanel::layoutEditor() {
    setSize(428, 430);
    power.setBounds(8, 6, 28, 28);
    power.setColour(TextButton::textColourOffId, (bool) slot["bypass"] ? palette.mutedText : palette.master);
    source.setButtonText(C::label(slot) + juce::String::fromUTF8("    ▾"));
    source.setBounds(92, 54, 200, 28);
    tap.setBounds(300, 54, 112, 28);
    tap.setButtonText((bool) slot["post"] ? "Post-fader" : "Pre-fader");
    tap.setEnabled((int) slot.getProperty("sourceLane", -1) < 0);
    remove.setButtonText(C::link(slot) ? "Unlink" : "Remove");
    remove.setColour(TextButton::textColourOffId, palette.destructive);
    advanced.setBounds(16, 388, 98, 28);
    advanced.setVisible(!C::send(slot) && !C::link(slot));
    remove.setBounds(advanced.isVisible() ? 120 : 16, 388, 84, 28);
    overview.setBounds(290, 388, 122, 28);
    for (TextButton* b : { &source, &tap, &remove, &overview }) {
        b->setVisible(true);
    }
    power.setVisible(true);
    if (C::send(slot)) {
        setupDial(dials[0], C::level, 148);
    } else {
        setupDial(dials[0], C::link(slot) ? C::depth : C::amount, 16);
        setupDial(dials[1], C::attack, 148);
        setupDial(dials[2], C::release, 280);
    }
}

void ConnectionPanel::setupDial(Dial& dial, Control c, int x) {
    dial.control = c;
    dial.setComponentID(c.key);
    dial.setName(c.label);
    dial.tint = owner.colour(slot.getParent());
    dial.syncTempo = String(c.key) == "release" && (bool) slot["sync"] ? (double) owner.session.project()["tempo"] : 0.;
    dial.setBounds(x, 254, 132, 108);
    dial.setRange(c.low, c.high, c.step);
    dial.setDoubleClickReturnValue(true, c.initial);
    dial.setValue(C::value(slot, c), dontSendNotification);
    dial.setVisible(true);
}

void ConnectionPanel::set(const Identifier& key, var value) {
    owner.send(object({ { "type", "setConnection" }, { "trackId", slot.getParent()["id"] },
            { "slotId", slot["id"] }, { key, value } }));
    refresh();
}

void ConnectionPanel::beginEdit(Control c) {
    editing = c;
    draft = slot.createCopy();
}

void ConnectionPanel::preview(double value) {
    draft.setProperty(editing.key, value, nullptr);
    auto& engine = owner.session.audio();
    if (auto* link = engine.connection(slot["id"])) {
        link->configure(draft, engine.sampleRate(), owner.session.project()["tempo"]);
    }
    repaint(plot);
}

void ConnectionPanel::commit() {
    if (!draft.isValid()) {
        return;
    }
    const auto value = C::value(draft, editing);
    draft = {};
    if (slot.isAChildOf(owner.session.project()) && C::value(slot, editing) != value) {
        set(editing.key, value);
    }
}

void ConnectionPanel::showAdvanced() {
    PopupMenu menu;
    menu.addSectionHeader("Hold");
    for (int ms : { 0, 10, 25, 50, 100 }) {
        menu.addItem(String(ms) + " ms", true, ms == C::value(slot, C::hold), [this, ms] { set("hold", ms); });
    }
    menu.addSeparator();
    menu.addItem("Sync release to tempo", true, slot["sync"], [this] { set("sync", !(bool) slot["sync"]); });
    owner.menu(menu, getPosition() + advanced.getBounds().getBottomLeft());
}

void ConnectionPanel::showAdd() {
    PopupMenu menu;
    for (auto track : owner.tracks) {
        PopupMenu actions;
        owner.addConnections(actions, track, -1);
        menu.addSubMenu(track["name"], actions);
    }
    owner.menu(menu, getPosition() + add.getBounds().getBottomLeft());
}

static int category(Tree effect) {
    return C::send(effect) ? 3 : C::link(effect) ? 2 : 1;
}

void ConnectionPanel::layoutList() {
    links.clear();
    for (auto track : owner.tracks) {
        for (auto effect : track) {
            if (C::native(effect) && (!filter || category(effect) == filter)) {
                links.push_back(effect);
            }
        }
    }
    first = jlimit(0, jmax(0, ((int) links.size() - 1) / page * page), first);
    const int count = jlimit(1, page, (int) links.size() - first);
    setSize(496, 174 + 40 * count);
    for (int i = 0; i < 4; ++i) {
        filters[i].setBounds(16 + i * 116, 54, 112, 28);
        filters[i].setToggleState(filter == i, dontSendNotification);
        filters[i].setVisible(true);
    }
    add.setBounds(16, getHeight() - 42, 136, 28);
    add.setVisible(true);
    add.setEnabled(!owner.tracks.empty());
    previous.setBounds(404, getHeight() - 42, 36, 28);
    next.setBounds(444, getHeight() - 42, 36, 28);
    previous.setVisible(first > 0);
    next.setVisible(first + page < (int) links.size());
}

void ConnectionPanel::paintList(Graphics& g) {
    g.setFont(TrackHeader::font(13.f));
    g.setColour(palette.mutedText);
    g.drawText("Source", 16, 90, 140, 22, Justification::centredLeft);
    g.drawText("Destination", 190, 90, 184, 22, Justification::centredLeft);
    g.drawText("Type", 370, 90, 100, 22, Justification::centredLeft);
    if (links.empty()) {
        g.drawText("No connections in this view", 16, 116, 450, 40, Justification::centredLeft);
    }
    for (int i = first; i < jmin((int) links.size(), first + page); ++i) {
        const auto effect = links[i];
        const auto track = effect.getParent();
        const auto peer = C::peer(effect);
        const int y = 116 + 40 * (i - first);
        if (i == hovered) {
            g.setColour(palette.areaSelection);
            g.fillRoundedRectangle(16.f, (float) y, 464.f, 40.f, 4.f);
        }
        g.setColour(palette.border);
        g.drawHorizontalLine(y, 16, 480);
        auto cell = [&](int x, int width, Tree channel, const String& text) {
            g.setColour(channel.isValid() ? owner.colour(channel) : palette.destructive);
            g.fillEllipse((float) x, y + 16.f, 8.f, 8.f);
            g.setColour(palette.text);
            g.drawText(text, x + 14, y, width - 14, 40, Justification::centredLeft);
        };
        const String name = track["name"];
        const bool send = C::send(effect);
        cell(20, 136, send ? track : peer, send ? name : C::label(effect));
        g.drawText(juce::String::fromUTF8("→"), 159, y, 24, 40, Justification::centred);
        cell(190, 174, send ? peer : track, send ? C::label(effect) : name + juce::String::fromUTF8(" · ") + effect["name"].toString());
        g.setColour(palette.mutedText);
        g.drawText((bool) effect["bypass"] ? String("Bypassed") : filters[category(effect)].getButtonText(),
                370, y, 105, 40, Justification::centredLeft);
    }
}

void ConnectionPanel::paint(Graphics& g) {
    g.fillAll(palette.surface);
    g.setColour(palette.raisedSurface);
    g.fillRect(0, 0, getWidth(), 40);
    g.setColour(palette.strongBorder);
    g.drawRect(getLocalBounds());
    g.setColour(palette.text);
    g.setFont(TrackHeader::font(17.f, true));
    if (slot.isValid()) {
        const String title = C::link(slot) ? "Link gain" : C::send(slot) ? "Send" : "Ducker";
        g.drawText(title + juce::String::fromUTF8("   ·   ") + slot.getParent()["name"].toString()
                + ((bool) slot["bypass"] ? "   (bypassed)" : ""), 42, 0, 336, 40, Justification::centredLeft);
        paintEditor(g);
    } else {
        g.drawText("Connections", 16, 0, 400, 40, Justification::centredLeft);
        paintList(g);
    }
}

void ConnectionPanel::paintEditor(Graphics& g) {
    g.setFont(TrackHeader::font(14.f));
    g.drawText(C::send(slot) ? "Send to" : C::link(slot) ? "Follow" : "Listen to", 16, 54, 74, 28, Justification::centredLeft);
    g.setColour(palette.border);
    g.drawHorizontalLine(376, 16, 412);
    const auto reading = history[(cursor + history.size() - 1) % history.size()];
    g.setFont(TrackHeader::font(13.f));
    g.setColour(owner.colour(C::send(slot) ? slot.getParent() : C::peer(slot)));
    g.drawText(C::send(slot) ? "Dry signal" : C::link(slot) ? "Envelope follower" : "Detector",
            16, 88, 156, 28, Justification::centredLeft);
    g.setColour(owner.colour(C::send(slot) ? C::peer(slot) : slot.getParent()));
    const String type = C::send(slot) ? "Send" : C::link(slot) ? "Gain offset" : "Reduction";
    g.drawText(type + "   " + String(reading.gainDb, 1) + " dB", 184, 88, 228, 28, Justification::centredRight);
    paintPlot(g);
}

void ConnectionPanel::paintPlot(Graphics& g) {
    g.setColour(palette.insetBackground);
    g.fillRoundedRectangle(plot.toFloat(), 4.f);
    g.setColour(palette.border.withAlpha(.55f));
    for (int i = 1; i < 8; ++i) {
        g.drawVerticalLine(plot.getX() + plot.getWidth() * i / 8, plot.getY(), plot.getBottom());
    }
    for (int i = 1; i < 4; ++i) {
        g.drawHorizontalLine(plot.getY() + plot.getHeight() * i / 4, plot.getX(), plot.getRight());
    }

    const auto settings = draft.isValid() ? draft : slot;
    const bool send = C::send(slot);
    const auto input = owner.colour(send ? slot.getParent() : C::peer(slot));
    const auto output = owner.colour(send ? C::peer(slot) : slot.getParent());
    auto area = plot.reduced(6, 10).toFloat();
    if (C::link(slot)) {
        g.setFont(TrackHeader::font(12.f));
        g.setColour(palette.mutedText);
        for (int i = -1; i <= 1; ++i) {
            g.drawText(String(24 * i), plot.getX() + 6, plot.getCentreY() - 15 - 41 * i, 24, 16, Justification::centredRight);
        }
        area = area.withTrimmedLeft(32).withTrimmedBottom(14.f).reduced(0.f, 4.f);
        g.drawText("Silence", (int) area.getX(), plot.getBottom() - 20, 80, 16, Justification::centredLeft);
        g.drawText("Peak", plot.getRight() - 86, plot.getBottom() - 20, 80, 16, Justification::centredRight);
    }
    const auto x = [&](float v) { return area.getX() + v * area.getWidth(); };
    Path path;
    if (C::link(slot)) {
        const float depth = C::value(settings, C::depth);
        const auto y = [&](float v) { return area.getCentreY() - v * area.getHeight() / 48.f; };
        float points[129];
        for (int i = 0; i <= 128; ++i) {
            points[i] = i / 128.f;
        }
        Buffer<float>(points, 129).pow((float) C::value(settings, C::bend)).mul(depth);
        path.startNewSubPath(x(0), y(0));
        for (int i = 1; i <= 128; ++i) {
            path.lineTo(x(i / 128.f), y(points[i]));
        }
        const auto reading = history[(cursor + history.size() - 1) % history.size()];
        g.setColour(input);
        g.drawVerticalLine(roundToInt(x(reading.input)), y(reading.gainDb), area.getBottom());
        g.fillEllipse(x(reading.input) - 3, y(reading.gainDb) - 3, 6, 6);
        g.setColour(output);
        g.fillEllipse(x(.5f) - 5, y(points[64]) - 5, 10, 10);
    } else {
        const float centre = area.getY() + area.getHeight() * (send ? .5f : .7f);
        const float height = area.getHeight() * (send ? .5f : .3f);
        std::array<float, 100> gains;
        if (send) {
            for (size_t i = 0; i < history.size(); ++i) {
                gains[i] = history[i].gainDb;
            }
            Buffer<float>(gains.data(), (int) gains.size()).mul(.11512925465f).exp();
        }
        for (int i = 0; i < (int) history.size(); ++i) {
            const auto point = history[(cursor + i) % history.size()];
            const float px = x(i / 99.f);
            const float amp = jmin(1.f, point.input) * height;
            g.setColour(input.withAlpha(.85f));
            g.drawLine(px, centre - amp, px, centre + amp, 3.f);
            const float y = send ? centre - jmin(height, amp * gains[(cursor + i) % history.size()])
                                 : area.getY() - point.gainDb * area.getHeight() / 24.f;
            if (!i) {
                path.startNewSubPath(px, y);
            } else {
                path.lineTo(px, y);
            }
        }
        if (!owner.session.audio().playing) {
            g.setColour(palette.mutedText);
            g.drawText("Play to monitor", plot, Justification::centred);
        }
    }
    g.setColour(output);
    g.strokePath(path, PathStrokeType(2.f, PathStrokeType::curved, PathStrokeType::rounded));
}

void ConnectionPanel::timerCallback() {
    if (!isVisible()) {
        stopTimer();
        return;
    }
    if (!owner.session.audio().playing) {
        if (cursor || history.back().input != 0.f) {
            history.fill({});
            cursor = 0;
            repaint(plot.expanded(0, 30));
        }
        return;
    }
    if (auto* link = owner.session.audio().connection(slot["id"])) {
        history[cursor] = link->meter.load();
        cursor = (cursor + 1) % (int) history.size();
        repaint(plot.expanded(0, 30));
    }
}

int ConnectionPanel::rowAt(Point<int> p) const {
    if (slot.isValid() || p.y < 116 || p.x < 16 || p.x > 480) {
        return -1;
    }
    const int i = (p.y - 116) / 40;
    return i < page && first + i < (int) links.size() ? first + i : -1;
}

void ConnectionPanel::mouseMove(const MouseEvent& e) {
    hovered = rowAt(e.getPosition());
    const bool curve = C::link(slot) && plot.contains(e.getPosition());
    setMouseCursor(curve ? MouseCursor::UpDownResizeCursor : hovered >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    repaint();
}

void ConnectionPanel::mouseExit(const MouseEvent&) {
    hovered = -1;
    repaint();
}

void ConnectionPanel::mouseDown(const MouseEvent& e) {
    moving = e.y < 40;
    if (moving) {
        dragger.startDraggingComponent(this, e);
    } else if (const int i = rowAt(e.getPosition()); i >= 0) {
        open(links[i]);
    } else if (C::link(slot) && plot.contains(e.getPosition())) {
        bending = true;
        beginEdit(C::bend);
    }
}

void ConnectionPanel::mouseDrag(const MouseEvent& e) {
    if (moving) {
        dragger.dragComponent(this, e, nullptr);
        constrain();
    } else if (bending) {
        const double direction = C::value(slot, C::depth) < 0 ? 1 : -1;
        preview(jlimit(.2, 4., C::value(slot, C::bend) - direction * e.getDistanceFromDragStartY() * .025));
    }
}

void ConnectionPanel::mouseUp(const MouseEvent&) {
    moving = false;
    if (bending) {
        bending = false;
        commit();
    }
}

void ConnectionPanel::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& wheel) {
    if (!slot.isValid()) {
        first = jlimit(0, jmax(0, (int) links.size() - page), first + (wheel.deltaY < 0 ? 1 : -1));
        refresh();
    }
}

}
