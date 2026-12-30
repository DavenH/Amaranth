#pragma once

#include "Project/NoteComparison.h"
#include "UI/EditHistory.h"
#include "UI/HistoryChange.h"
#include "UI/Palette.h"

namespace Daw {

class NoteReview final : public juce::Component, private juce::ListBoxModel, public juce::SettableTooltipClient {
public:
    NoteReview(const Theme&, int revision, const juce::String& current, const juce::String& source,
            std::vector<NoteComparison> changes);
    ~NoteReview() override;

    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

    void close();
    void setPlaybackPosition(double beat);
    void visibilityChanged() override;
    void browse(HistoryTimeline, EditHistory::Reader, EditHistory::Audition);
    juce::Rectangle<int> hoverBounds() const { return hovered; }
    bool browsing() const { return history != nullptr; }
    std::function<void()> dismissed;
    std::function<void(EditHistory::Target, bool branch)> usePoint;
    int revision() const { return scoreRevision; }
    void refreshHistory(int version, HistoryTimeline);

private:
    int scoreRevision;
    using Area = juce::Rectangle<int>;
    using Passage = NoteComparison::Passage;
    struct Tab final : juce::TextButton {
        Tab(const Theme&, int index, const juce::String& title);
        void paintButton(juce::Graphics&, bool over, bool down) override;

        const Theme& palette;
        const int index;
        int actionWidth = 0;
    };

    int getNumRows() override;
    juce::String getTooltipForRow(int row) override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged(int row) override;
    void updateComparison(const juce::var&, const juce::var&);
    void selectView(int index);
    void highlightView(int index);
    void layoutActions();
    bool showingNotes() const;
    const NoteComparison& notes() const;
    void showPassage(int index);
    void paintGrid(juce::Graphics&, const Passage&);
    Area interval(const Passage&) const;

    const Theme& palette;
    std::unique_ptr<EditHistory> history;
    std::vector<NoteComparison> patterns;
    std::vector<HistoryChange> settings;
    juce::String emptyMessage;
    Amaranth::VectorKeyPainter keyPainter;
    juce::ListBox list;
    Tab current, overlay, incoming;
    juce::TextButton restore { "Restore..." }, branch { "Branch..." };
    IconButton done { Icon::Close };
    juce::TextButton previous { "<" }, next { ">" };
    Area title, counter, overview, grid, sidebar, hovered;
    int selectedRow = 0;
    int passage = 0;
    int view = 1;
    float cursor = -1.f;
    std::vector<std::pair<Area, juce::String>> hints;
};

}
