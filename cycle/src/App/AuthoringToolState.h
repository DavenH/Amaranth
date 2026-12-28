#pragma once

class Settings;
class SingletonRepo;

// Original global authoring tool choice. Native capture settlement belongs to
// its host; selecting a tool does no document, history or graphical DSP work.
class AuthoringToolState final {
public:
    explicit AuthoringToolState(SingletonRepo& repo);

    int selected() const;
    bool select(int tool);
    bool cycle();
    static bool selectable(int tool);
    static int nextTool(int current);

private:
    Settings& settings;
};
