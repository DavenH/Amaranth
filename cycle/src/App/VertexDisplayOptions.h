#pragma once

class Settings;
class SingletonRepo;

// Original global display preferences. Settings retains persistence;
// callers retain their existing repaint-only delivery.
class VertexDisplayOptions final {
public:
    struct PointSizeSelection {
        bool accepted {};
        bool changed {};
    };

    explicit VertexDisplayOptions(SingletonRepo& repo);

    int rawHoverOnly() const;
    bool checked() const;
    bool toggleHoverOnly();

    int rawScales() const;
    bool scalesChecked() const;
    bool toggleScales();

    int rawPointSize() const;
    PointSizeSelection selectPointSize(int scale);

private:
    Settings& settings;
};
