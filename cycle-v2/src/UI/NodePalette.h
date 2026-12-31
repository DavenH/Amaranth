#pragma once

#include <JuceHeader.h>

#include "Graph/NodeGraph.h"

namespace CycleV2 {

class NodePalette {
public:
    struct Entry {
        NodeKind kind;
        const char* label;
    };

    struct Section {
        const char* title;
        const Entry* entries {};
        int entryCount {};
    };

    void setWorkspaceBounds(Rectangle<float> bounds) { workspace = bounds; }
    Rectangle<float> workspaceBounds() const { return workspace; }
    int sectionCount() const;
    const Section& section(int sectionIndex) const;
    std::vector<std::pair<String, Rectangle<float>>> pointerTargets() const;
    Rectangle<float> groupBounds(int sectionIndex) const;
    int activeSection() const { return activeSectionIndex; }
    int findSectionAt(Point<float> position) const;
    bool updateHover(Point<float> position);
    bool close();

private:
    Rectangle<float> workspace;
    int activeSectionIndex { -1 };
};

}
