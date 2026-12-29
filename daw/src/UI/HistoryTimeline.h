#pragma once

#include "Project/Project.h"

namespace Daw {

// Indices are local to one immutable review. Only stable IDs leave this model.
struct HistoryTimeline {
    struct Point {
        juce::String id, branch, label, time;
        int parent = -1;
        int before = -1;
        int lane = 0;
        bool revision = false;
        bool named = false;
        bool dayCheckpoint = false;
        bool abandoned = false;
        bool end = false;

        juce::var request() const;
    };

    HistoryTimeline(const juce::var& journal, const juce::var& versions);
    std::vector<Point> points;
    int current = 0;
    int lanes = 1;

private:
    void assignLanes(const juce::String& active);
};

}
