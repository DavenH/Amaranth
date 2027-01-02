#pragma once

#include "TailEditor.h"
#include "EditorFonts.h"

namespace Effects {

class TailSession {
public:
    TailSession(Processor& owner, TailState& state) : effect(owner), tail(state) {}

    enum class Edit { Mesh, Envelope, Stereo };
    void begin(Edit kind);
    void finish();
    void undo(bool redo);
    bool available(bool redo) const;
    void reset();
    void select(int channel);
    void link(int source);
    bool different() const;
    void copyParameters(int from, int to);

    float duration() const { return effect.state.getRawParameterValue("length")->load(); }
    float cursor() const {
        const float play = tail.playhead.load();
        return play >= 0 ? play : time;
    }

    Processor& effect;
    TailState& tail;
    int focus = 3;
    float time = 0.25f;
    bool spectrum[2] {};

private:
    struct Change {
        Edit kind;
        int side;
        bool linked;
        std::vector<TailDesign> designs;
        std::vector<float> values;
    };

    Change capture(Edit kind, int side) const;
    std::optional<Change> before;
    std::vector<Change> history[2];
};

namespace TailView {

class ToolButton final : public TextButton {
public:
    using TextButton::TextButton;
    void paintButton(Graphics& g, bool hover, bool down) override;
};

inline const Colour warm(0xffffb378), mint(0xff8ed3ca), ink(0xffe2e8ef), grey(0xff9eafc1);
void panel(Graphics& g, Rectangle<float> bounds, Colour fill = Colour(0xff10151b));
void tag(Graphics& g, String name, Point<float> centre, Colour colour);
void ghost(Graphics& g, const Path& path);
void timeGrid(const Plot& plot, float length, float cursor = -1);
void button(Component& parent, TextButton& target, String id, std::function<void()> action);

}

std::unique_ptr<Component> createTailMeshEditor(TailSession& session);
std::unique_ptr<Component> createTailGainEditor(TailSession& session);

}
