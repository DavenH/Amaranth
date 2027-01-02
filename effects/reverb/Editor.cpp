#include "Session.h"

namespace Effects {

namespace TailView {

void ToolButton::paintButton(Graphics& g, bool hover, bool down) {
    const auto box = getLocalBounds().toFloat().reduced(0.5f);
    const bool icon = getWidth() <= 32;
    const bool outline = getComponentID() == "ping" || getComponentID() == "pairNext";
    const bool active = getToggleState();
    if (active || outline || hover) {
        g.setColour(active ? Colour(0xff493728) : Colour(0xff263240).brighter(down ? 0.3f : hover ? 0.14f : 0.f));
        g.fillRoundedRectangle(box, 4);
    }
    if (outline) {
        g.setColour(active ? Colour(0xff8c6247) : Colour(0xff445261));
        g.drawRoundedRectangle(box, 4, 1);
    }
    g.setColour((active ? warm : icon ? grey : ink).withAlpha(isEnabled() ? 1.f : 0.35f));
    g.setFont(icon ? Font(FontOptions(19.f)) : Fonts::readout());
    g.drawText(getButtonText(), box, Justification::centred);
}

void panel(Graphics& g, Rectangle<float> bounds, Colour fill) {
    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 6);
    g.setColour(Colour(0xff343e49));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 6, 1);
}

void tag(Graphics& g, String name, Point<float> centre, Colour colour) {
    const auto font = Fonts::caption();
    const auto box = Rectangle<float>(font.getStringWidthFloat(name) + 16, 19).withCentre(centre);
    g.setColour(Colour(0xff1b252e));
    g.fillRoundedRectangle(box, 4);
    g.setColour(colour.withAlpha(0.5f));
    g.drawRoundedRectangle(box, 4, 0.8f);
    g.setColour(colour);
    g.setFont(font);
    g.drawText(name, box, Justification::centred);
}

void ghost(Graphics& g, const Path& path) {
    const float dashes[] { 5, 4 };
    Path dashed;
    PathStrokeType(1.5f).createDashedStroke(dashed, path, dashes, 2);
    g.setColour(Colour(0xb497dafe));
    g.fillPath(dashed);
}

void timeGrid(const Plot& plot, float length, float cursor) {
    const auto a = plot.area;
    for (int i = 0; i <= 8; ++i) {
        const float x = a.getX() + a.getWidth() * i / 8;
        const auto text = length < 1 ? String(roundToInt(length * 125 * i)) + " ms"
                                     : String(length * i / 8, 2) + " s";
        if (cursor < 0 || std::abs(x - cursor) > 49) {
            plot.label(text, x, a.getBottom() + 14);
        }
    }
}

void button(Component& parent, TextButton& target, String id, std::function<void()> action) {
    parent.addAndMakeVisible(target);
    target.setComponentID(id);
    target.setMouseCursor(MouseCursor::PointingHandCursor);
    target.onClick = std::move(action);
}

}

namespace {

using namespace TailView;
using Amaranth::Properties::PropertySegmentedSelector;

// Keep the link action visually distinct from the two channel targets.
class ChannelButton final : public TextButton {
public:
    ChannelButton(String name, String id, int end) :
            TextButton(name)
        ,   edge(end) {
        setComponentID(id);
        setMouseCursor(MouseCursor::PointingHandCursor);
        setTooltip(edge == 0 ? "Edit both channels together" : "Edit the " + id + " envelope and EQ");
    }

    void paintButton(Graphics& g, bool hover, bool down) override {
        const auto a = getLocalBounds().toFloat();
        const auto active = getToggleState();
        auto shape = a.reduced(0, 0.5f);
        Path path;
        path.addRoundedRectangle(shape.getX(), shape.getY(), shape.getWidth(), shape.getHeight(),
                4, 4, edge < 0, edge > 0, edge < 0, edge > 0);
        g.setColour(active ? Colour(0xff294643) : Colour(0xff141b22).brighter(down ? 0.18f : hover ? 0.1f : 0.f));
        g.fillPath(path);
        g.setColour(active ? Colour(0xffabeee2) : hover ? ink : Colour(0xffaebac8));
        g.setFont(active ? Amaranth::headingFont(14.f) : Fonts::readout());
        if (edge == 0) {
            drawChain(g, a.getCentre().translated(-23, 0));
        }
        g.drawText(getButtonText(), a.translated(edge == 0 ? 10.f : 0.f, 0.f), Justification::centred);
    }

private:
    static void drawChain(Graphics& g, Point<float> centre) {
        Path path;
        for (float sign : { -1.f, 1.f }) {
            path.startNewSubPath(sign, -2.7f);
            path.lineTo(5 * sign, -2.7f);
            path.cubicTo(8.6f * sign, -2.7f, 8.6f * sign, 2.7f, 5 * sign, 2.7f);
            path.lineTo(sign, 2.7f);
        }
        path.startNewSubPath(-3, 0);
        path.lineTo(3, 0);
        path.applyTransform(AffineTransform::rotation(-MathConstants<float>::pi / 4)
                .translated(centre.x, centre.y));
        g.strokePath(path, PathStrokeType(1.15f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const int edge;
};

class Channels final : public Component {
public:
    Channels() {
        for (auto* button : { &left, &link, &right }) {
            addAndMakeVisible(*button);
            button->onClick = [this, button] { onChange(button->getComponentID()); };
        }
    }

    void select(const String& id) {
        for (auto* button : { &left, &link, &right }) {
            button->setToggleState(button->getComponentID() == id, dontSendNotification);
        }
    }

    void resized() override {
        auto row = getLocalBounds();
        left.setBounds(row.removeFromLeft(31));
        right.setBounds(row.removeFromRight(31));
        link.setBounds(row);
    }

    void paintOverChildren(Graphics& g) override {
        g.setColour(Colour(0xff465463));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 4, 1);
        for (int x : { link.getX(), right.getX() }) {
            g.drawVerticalLine(x, 1, getHeight() - 1.f);
        }
    }

    std::function<void(String)> onChange;

private:
    ChannelButton left { "L", "left", -1 };
    ChannelButton link { "Linked", "linked", 0 };
    ChannelButton right { "R", "right", 1 };
};

class TailEditor final : public Component, private Timer {
public:
    TailEditor(Processor& processor, TailState& state, Component& editor) :
            session(processor, state)
        ,   tail(state)
        ,   mesh(createTailMeshEditor(session))
        ,   gain(createTailGainEditor(session))
        ,   recall(state.recall.load()) {
        setComponentID("tail");
        setWantsKeyboardFocus(true);
        addAndMakeVisible(*mesh);
        addChildComponent(*gain);
        addAndMakeVisible(channel);
        for (auto* selector : { &tool, &background }) {
            Fonts::styleSelector(*selector);
            addAndMakeVisible(*selector);
        }
        button(editor, play, "ping", [this] { tail.requestAudition(); });
        button(editor, undo, "undo", [this] { step(false); });
        button(editor, redo, "redo", [this] { step(true); });
        undo.setTooltip("Undo curve edit");
        redo.setTooltip("Redo curve edit");
        button(*this, help, "help", [this] { showHelp(); });
        tool.onChange = [this](const String& id) {
            mesh->setVisible(id == "mesh");
            gain->setVisible(id == "gain");
            refresh();
        };
        channel.onChange = [this](const String& id) { choose(id); };
        background.onChange = [this](const String& value) {
            session.spectrum[mesh->isVisible()] = value == "spectrum";
            repaint();
        };
        tool.setSelectedValue("mesh");
        tail.visible = true;
        tail.wake();
        refresh();
        startTimerHz(30);
    }

    ~TailEditor() override { tail.visible = false; }

    void resized() override {
        undo.setBounds(122, 9, 30, 26);
        redo.setBounds(156, 9, 30, 26);
        play.setBounds(getRight() - 216, 8, 98, 28);
        tool.setBounds(0, 12, 232, 30);
        channel.setBounds(277, 13, 144, 29);
        background.setBounds(getWidth() - 196, 12, 160, 30);
        help.setBounds(getWidth() - 26, 14, 25, 25);
        mesh->setBounds(getLocalBounds());
        gain->setBounds(getLocalBounds());
    }

    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff171d24));
        g.setColour(grey);
        g.setFont(Fonts::readout());
        g.drawText("Background", background.getX() - 100, 12, 90, 30, Justification::centredRight);
        g.setColour(Colour(0xff39414b));
        for (int x : { 254, 441 }) {
            g.drawVerticalLine(x, 18, 36);
        }
    }

    bool keyPressed(const KeyPress& key) override {
        if (key.getKeyCode() == 'Z' && key.getModifiers().isCommandDown()) {
            step(key.getModifiers().isShiftDown());
            return true;
        }
        if (key == KeyPress::spaceKey) {
            tail.requestAudition();
            return true;
        }
        return false;
    }

private:
    void timerCallback() override {
        const float playTime = tail.playhead.load();
        if (lastRevision != tail.revision || playTime != lastTime || undo.isEnabled() != session.available(false)) {
            lastTime = playTime;
            lastRevision = tail.revision;
            refresh();
        }
    }

    void refresh() {
        if (recall != tail.recall) {
            recall = tail.recall;
            session.reset();
        }
        const auto active = tail.linked ? "linked" : tail.side() ? "right" : "left";
        channel.select(active);
        const bool spectral = mesh->isVisible();
        auto* option = dynamic_cast<Button*>(background.findChildWithID("base"));
        option->setButtonText(spectral ? "EQ map" : "Waveform");
        background.setSelectedValue(session.spectrum[spectral] ? "spectrum" : "base");
        undo.setEnabled(session.available(false));
        redo.setEnabled(session.available(true));
        repaint();
    }

    void step(bool forward) {
        session.undo(forward);
        refresh();
    }

    void choose(String id) {
        if (id != "linked") {
            session.select(id == "right");
        } else if (!tail.linked && session.different()) {
            PopupMenu menu;
            menu.addSectionHeader("Link envelope and EQ");
            menu.addItem(1, "Use left for both");
            menu.addItem(2, "Use right for both");
            menu.showMenuAsync(PopupMenu::Options().withTargetComponent(channel),
                    [safe = SafePointer<TailEditor>(this), generation = recall](int result) {
                        if (safe && generation == safe->tail.recall && result) {
                            safe->session.link(result - 1);
                            safe->refresh();
                        }
                    });
        } else if (!tail.linked) {
            session.link(0);
        }
        refresh();
    }

    void showHelp() {
        PopupMenu menu;
        menu.addSectionHeader(mesh->isVisible() ? "Spectral EQ" : "Envelope");
        if (mesh->isVisible()) {
            menu.addItem(1, "Drag rail endpoints to sweep. Pair next preserves their spacing.", false);
            menu.addItem(2, "Drag a hollow grip to bend. Scroll to sharpen. Right-click to reset.", false);
            menu.addItem(3, "Drag empty space to scrub. Double-click a rail to add a time point.", false);
            menu.addItem(4, "Drag the EQ line or Option-drag a vertex for sharpness.", false);
            menu.addItem(5, "Click to add an EQ vertex. Right-click to remove it.", false);
        } else {
            menu.addItem(1, "Drag the foot for pre-delay. Drag the peak for attack and early gain.", false);
            menu.addItem(2, "Click to add a decay point. Drag a grip to bend.", false);
        }
        menu.addItem(6, "L and R edit separate envelopes and EQ. Dashed lines show the other side.", false);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(help));
    }

    TailSession session;
    TailState& tail;
    std::unique_ptr<Component> mesh, gain;
    int recall;
    int lastRevision = -1;
    float lastTime = -1;
    ToolButton play { String::fromUTF8("▶   Test ping") };
    ToolButton undo { String::fromUTF8("↶") };
    ToolButton redo { String::fromUTF8("↷") };
    ToolButton help { "?" };
    PropertySegmentedSelector tool {{
        { "Envelope", "gain", "gain" }, { "Spectral EQ", "mesh", "mesh" }
    }};
    Channels channel;
    PropertySegmentedSelector background {{
        { "EQ map", "base", "base" }, { "Spectrum", "spectrum", "spectrum" }
    }};
};

}

std::unique_ptr<Component> createTailEditor(Processor& effect, TailState& state, Component& editor) {
    return std::make_unique<TailEditor>(effect, state, editor);
}

}
