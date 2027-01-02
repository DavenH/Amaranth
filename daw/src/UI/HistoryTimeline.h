#pragma once

#include <optional>

#include "Project/Project.h"
#include "UI/Icons.h"

namespace Daw {

// Indices are local to one immutable review. Only stable IDs leave this model.
struct HistoryTimeline {
    struct Point {
        juce::String id, branch, label;
        juce::Time created;
        int parent = -1;
        int before = -1;
        int lane = 0;
        bool revision = false;
        bool named = false;
        bool dayCheckpoint = false;
        juce::String retainedLabel;
        bool priorScore = false;
        bool end = false;
        bool fork = false;
        std::optional<Icon> icon;
        juce::String element, property;
        juce::Range<int> run;
        juce::String original, edited, subject, kind, action, event;
        bool mixedRun = false;
        juce::var plugin;

        juce::String description() const;
        juce::String caption() const;
        juce::String changeFrom(const Point& start) const;
        juce::var request(juce::String operation = {}) const;
    };

    HistoryTimeline(const juce::var& journal, const juce::var& versions);
    static juce::String age(juce::Time created, juce::Time now);
    std::vector<Point> points;
    int current = 0;
    int lanes = 1;
    int priorScores = 0;

private:
    void groupEdits();
    void assignLanes(const juce::String& active);
};

}
