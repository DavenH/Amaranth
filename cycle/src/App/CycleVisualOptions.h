#pragma once

class Settings;
class SingletonRepo;

// Original app-global Visual preferences. Settings owns storage; these commands
// intentionally publish no preset change, Undo entry or preparation request.
class CycleVisualOptions final {
public:
    struct Facts {
        int snapMode {};
        int collisionDetection {};
        int updateGfxRealtime {};
        int selectWithRight {};
        int nativeDialogs {};

        bool operator==(const Facts& other) const;
        bool operator!=(const Facts& other) const { return !(*this == other); }
    };

    explicit CycleVisualOptions(SingletonRepo& repo);

    Facts facts() const;
    // Every boolean is accepted; setters return whether stored state changed.
    bool setSnapToGrid(bool checked);
    bool setPreventLineCollisions(bool checked);
    bool setUpdateGraphicsDuringDrags(bool checked);
    bool setSelectWithRightClick(bool checked);
    bool setNativeFileDialogs(bool checked);
    bool useNativeChooser(bool forDirectory) const;

private:
    bool assign(int setting, bool checked);

    Settings& settings;
};
