#pragma once

#include "UI/NoteReview.h"

namespace Daw {

// The review owns the two history points. This view owns a single pattern selection.
class MidiTransferView final : public juce::Component {
public:
    static std::unique_ptr<MidiTransferView> open(NoteReview&);
    ~MidiTransferView() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void visibilityChanged() override;
    void setPlaybackPosition(double beat);
    bool sounding() const { return listening; }

    using Mark = NoteComparison::Mark;
    using Area = juce::Rectangle<int>;
    void beginPage();
    bool display(Mark&, int view) const;
    void addHit(const Mark&, Area);
    bool muted(const Mark&) const;
    void paintChecks(juce::Graphics&, Area);
    bool choose(juce::Point<int>);
    juce::String hint(juce::Point<int>, Area&) const;

private:
    struct Conflict {
        juce::String id, field;
        juce::var current, incoming;
        juce::String take;
    };
    struct Hit {
        Area bounds;
        juce::String id;
        NoteComparison::Side side;
    };

    MidiTransferView(NoteReview&, juce::var command, juce::var preview, juce::String label,
            juce::String active, NoteComparison pattern, juce::String links);
    void selectAll(bool include);
    void changeConflict(int index);
    void resolve(bool incoming);
    int conflictFor(const juce::String&) const;
    void update();
    void showPreview(juce::var);
    void updateControls();
    void toggleAudition();
    void stop();
    void dismiss();
    void apply();
    void lookAndFeelChanged() override;

    NoteReview& browser;
    const Theme& palette;
    juce::var request, proposal;
    juce::String source, destination;
    NoteReview roll;
    std::set<juce::String> events, selected;
    std::map<juce::String, double> incomingBeats;
    std::set<juce::String> accepted;
    std::map<juce::String, juce::var> result;
    std::vector<Conflict> conflicts;
    std::map<juce::String, int> byEvent;
    std::vector<Hit> hits;
    int conflict = 0;
    bool listening = false;
    juce::TextButton all { "All" }, none { "None" }, reset { "Reset" }, commit { "Apply" };
    juce::TextButton keep { "Keep current" }, take { "Take incoming" };
    IconButton earlier { Icon::Earlier }, later { Icon::Later }, headphones { Icon::Headphones }, close { Icon::Close };
    juce::Label link;
    Area header, footer, indicator, count, clipName, trackName;
};

}
