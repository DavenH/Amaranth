#pragma once

#include <cstdint>

class Unison;

// Control-side selection and live editing over a borrowed owner. The caller
// serializes document/command access with the source lock and owns publication.
class UnisonEditorState {
public:
    explicit UnisonEditorState(Unison& unison);

    int selectedVoice() const;
    void reconcile();
    int voiceCount() const;
    bool groupMode() const;
    double parameterValue(int index) const;

    // Selection projects legacy codec slots, never audio-voice state.
    bool selectVoice(int index);
    void projectSelection();
    void setMode(bool group);
    bool addVoice();
    bool removeVoice();

    // Preserve the source's DSP-update result (not command acceptance).
    bool setParameter(int index, double value, bool further = true);

    // Live capture only: no history or undo actions. Structural commands end
    // the edit, keeping its applied value; a document restore discards capture.
    // Update, commit and cancel report value changes, not the source DSP bool.
    bool beginEdit(int index);
    bool updateEdit(double value);
    bool commitEdit();
    bool cancelEdit();
    bool editing() const;

private:
    struct Edit {
        int index { -1 };
        int voice {};
        bool group {};
        std::uint64_t generation {};
        double before {};
    };

    int selection {};
    std::uint64_t loadGeneration {};
    Edit edit;
    Unison& unison;
};
