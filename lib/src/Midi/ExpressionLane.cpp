#include "Midi/ExpressionLane.h"
#include "Midi/NoteTools.h"
#include "Midi/PresetMidiEditor.h"
#include "Midi/VoiceModulation.h"

namespace Amaranth {

using namespace juce;

namespace {

constexpr const char* modes[] { "Focus", "Compare", "One note", "Isolate", "All curves" };

}

void PresetMidiEditor::setVoiceTargets(std::map<int, String> names) {
    if (tools) {
        tools->lane.setTargets(std::move(names));
    }
}

void PresetMidiEditor::restoreNoteTools(const PresetMidiEditor& prior) {
    if (!tools || !prior.tools || automationOnly) {
        return;
    }
    selectNote(-1);
    tools->restore(*prior.tools);
    std::map<String, int> ids;
    for (int i = 0; i < (int) sequence.notes.size(); ++i) {
        ids.emplace(sequence.notes[i].eventId, i);
    }
    for (int old : prior.selectedNotes) {
        const auto& id = prior.sequence.notes[old].eventId;
        const int index = id.isEmpty() ? old : ids.count(id) ? ids.at(id) : -1;
        if (isPositiveAndBelow(index, (int) sequence.notes.size())) {
            selectedNotes.insert(index);
            if (old == prior.selectedNote || selectedNote < 0) {
                selectedNote = index;
            }
        }
    }
    resized();
    repaint();
}

void ExpressionLane::restoreView(const ExpressionLane& prior) {
    ownsKeys = prior.ownsKeys;
    view = prior.view;
    target = prior.target;
    fraction = prior.fraction;
    expanded = prior.expanded;
    linked = prior.linked;
    track = prior.track;
    trackActive = prior.trackActive;
}

int ExpressionLane::trackController() const {
    int first = -1;
    for (const auto& region : editor.controlRegions) {
        if (isPositiveAndBelow(region.controller, 128)) {
            if (region.controller == track) {
                return track;
            }
            if (first < 0) {
                first = region.controller;
            }
        }
    }
    return first;
}

void ExpressionLane::setTargets(std::map<int, String> next) {
    if (next != names) {
        names = std::move(next);
        editor.repaint();
    }
}

int ExpressionLane::primary() const {
    return editor.selectedNote;
}

NoteExpression& ExpressionLane::shape(int index) const {
    return editor.sequence.notes[index].expression;
}

int ExpressionLane::current() const {
    if (primary() < 0 || shape(primary()).modulation.empty()) {
        return -1;
    }
    const auto& lanes = shape(primary()).modulation;
    return lanes.count(target) ? target : lanes.begin()->first;
}

const NoteCurve* ExpressionLane::curve(Trace trace) const {
    if (trace.note >= 0) {
        const auto& lanes = shape(trace.note).modulation;
        if (const auto it = lanes.find(trace.id); it != lanes.end()) {
            return &it->second;
        }
    }
    return nullptr;
}

std::set<int> ExpressionLane::destinations() const {
    if (linked) {
        return editor.selectedNotes;
    }
    return primary() < 0 ? std::set<int>{} : std::set<int>{ primary() };
}

String ExpressionLane::name(int id) const {
    if (id < VoiceModulation::firstUtility) {
        const auto* label = MidiMessage::getControllerName(id);
        return "CC " + String(id) + (label ? "  " + String(label) : String());
    }
    if (auto it = names.find(id); it != names.end()) {
        return it->second;
    }
    return "Utility " + String(id - VoiceModulation::firstUtility + 1) + " (offline)";
}

String ExpressionLane::voiceName(int index) const {
    return index < 0 ? "No note" : MidiMessage::getMidiNoteName(editor.sequence.notes[index].pitch, true, true, 3);
}

float ExpressionLane::noteHeight(float available) const {
    if (expanded || available <= 0.f) {
        return 0.f;
    }
    // Leave 70 px of plot at the compact default and allow a smaller plot on drag.
    const float limit = jmax(available * .25f, available - 110.f);
    const float preferred = fraction > 0.f ? fraction * available
            : jmin(available * .4f, jmax(available * .25f, available - 124.f));
    return (float) roundToInt(jmin(preferred, limit));
}

ExpressionLane::Area ExpressionLane::bar() const {
    return { 0.f, editor.noteGrid().getBottom(), (float) editor.getWidth(), MidiEditorPalette::dividerHeight + 28.f };
}

ExpressionLane::Area ExpressionLane::divider() const {
    return bar().withHeight(MidiEditorPalette::dividerHeight);
}

ExpressionLane::Area ExpressionLane::plot() const {
    const auto grid = editor.noteGrid();
    const auto top = bar().getBottom();
    const bool compact = editor.getHeight() - top < 140.f;
    const float y = top + (compact ? 9.f : 12.f);
    return { grid.getX(), y, grid.getWidth(), jmax(1.f, editor.getHeight() - y - (compact ? 9.f : 14.f)) };
}

ExpressionLane::Area ExpressionLane::span(int index) const {
    const auto bounds = editor.noteBounds(editor.sequence.notes[index]);
    return plot().withX(bounds.getX()).withWidth(bounds.getWidth());
}

ExpressionLane::Point ExpressionLane::position(int index, const Knot& point) const {
    const auto box = span(index);
    return { box.getX() + box.getWidth() * shape(index).local(point.time),
            box.getCentreY() - point.pitch * box.getHeight() * .5f };
}

std::vector<ExpressionLane::Tab> ExpressionLane::tabs() const {
    std::vector<Tab> items;
    auto row = bar().withTrimmedTop(MidiEditorPalette::dividerHeight).reduced(3, 2);
    const bool compact = row.getWidth() < 580;
    items.push_back({ row.removeFromLeft(compact ? 50 : plot().getX() - 4), Voice, voiceName(primary()) });
    items.push_back({ row.removeFromRight(28), Expand, expanded ? "Restore notes" : "Expand expression" });
    items.push_back({ row.removeFromRight(91), Visibility, modes[view] });
    items.push_back({ row.removeFromRight(55), Edit, "Edit" });
    if (editor.selectedNotes.size() > 1 && row.getWidth() > 155) {
        auto link = row.removeFromRight(compact ? 56 : 86);
        if (focusedController() < 0) {
            items.push_back({ link, Link, compact ? "Link" : "Link edits" });
        }
    }
    const int cc = trackController();
    if (cc >= 0 && (row.getWidth() >= 196 || focusedController() >= 0)) {
        items.push_back({ row.removeFromRight(compact ? 89 : 119), Track, (compact ? "CC " : "Track CC ") + String(cc) });
    }
    if (current() >= 0) {
        const Font font(FontOptions(13.f));
        const auto& lanes = shape(primary()).modulation;
        std::vector<Tab> targets;
        targets.reserve(lanes.size());
        float total = 30.f;
        for (const auto& [id, _] : lanes) {
            const auto label = name(id);
            const float width = jlimit(70.f, 190.f, GlyphArrangement::getStringWidth(font, label) + 30.f);
            targets.push_back({ row.withWidth(width), id, label });
            total += width;
        }
        const bool overflow = total > row.getWidth();
        const float reserve = overflow ? 58.f : 30.f;
        if (overflow) {
            const auto active = std::find_if(targets.begin(), targets.end(), [&](const auto& t) { return t.id == current(); });
            std::rotate(targets.begin(), active, std::next(active));
        }
        for (auto& tab : targets) {
            const float space = jmax(0.f, row.getWidth() - reserve);
            if (tab.bounds.getWidth() <= space || tab.id == current()) {
                tab.bounds = row.removeFromLeft(jmin(tab.bounds.getWidth(), space));
                items.push_back(tab);
            }
        }
        if (overflow) {
            items.push_back({ row.removeFromLeft(28), More, "More curves" });
        }
    }
    items.push_back({ row.removeFromLeft(30), Add, "+" });
    return items;
}

std::vector<ExpressionLane::Trace> ExpressionLane::traces() const {
    std::vector<Trace> result;
    const int id = current();
    for (int note : editor.selectedNotes) {
        if (note != primary() && view != Isolate && view != OneNote && span(note).intersects(plot())) {
            for (const auto& item : shape(note).modulation) {
                if (view == All || item.first == id) {
                    result.push_back({ note, item.first });
                }
            }
        }
    }
    if (id >= 0) {
        if (view != Compare && view != Isolate) {
            for (const auto& item : shape(primary()).modulation) {
                if (item.first != id) {
                    result.push_back({ primary(), item.first });
                }
            }
        }
        result.push_back({ primary(), id });
    }
    return result;
}

void ExpressionLane::select(int note, int id) {
    reset();
    editor.selectedNote = note;
    target = id;
    if (trackActive) {
        trackActive = false;
        editor.clearControlGesture();
        editor.selectedControl = editor.hoveredControl = -1;
        editor.resized();
    }
    editor.repaint();
}

void ExpressionLane::menu(const Tab& tab) {
    const int button = tab.id;
    PopupMenu menu;
    menu.setLookAndFeel(&editor.getLookAndFeel());
    if (button == Track) {
        for (int cc : editor.controllers) {
            if (isPositiveAndBelow(cc, 128)) {
                menu.addItem(cc + 1, name(cc), true, cc == focusedController());
            }
        }
    } else if (button == More) {
        for (const auto& [id, _] : shape(primary()).modulation) {
            menu.addItem(id, name(id), true, id == current());
        }
    } else if (button == Add) {
        if (!names.empty()) {
            menu.addSectionHeader("Voice modulation");
        }
        for (const auto& [id, label] : names) {
            menu.addItem(id, label, true, curve({ primary(), id }) != nullptr);
        }
        if (primary() >= 0) {
            for (const auto& [id, _] : shape(primary()).modulation) {
                if (!names.count(id)) {
                    menu.addItem(id, name(id), true, true);
                }
            }
        }
        menu.addSectionHeader("MIDI member channel");
        for (int start = 1; start < 120; start += 20) {
            PopupMenu group;
            const int end = jmin(119, start + 19);
            for (int id = start; id <= end; ++id) {
                group.addItem(id, name(id), true, curve({ primary(), id }) != nullptr);
            }
            menu.addSubMenu("CC " + String(start) + " – " + String(end), group);
        }
    } else if (button == Visibility) {
        for (int i = Focus; i <= All; ++i) {
            menu.addItem(i + 1, modes[i], true, view == i);
        }
    } else if (button == Voice) {
        for (int index : editor.selectedNotes) {
            const auto beats = editor.sequence.notes[index].startSeconds * editor.sequence.tempoBpm / 60.;
            PopupMenu::Item item(voiceName(index));
            item.itemID = index + 1;
            item.isTicked = index == primary();
            item.shortcutKeyDescription = "beat " + String(beats + 1., 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
            menu.addItem(std::move(item));
        }
    } else {
        const bool shared = focusedController() >= 0;
        menu.addItem(Copy, "Copy expression", !shared && primary() >= 0);
        menu.addItem(CopyCurve, "Copy curve", shared || current() >= 0);
        menu.addItem(CopyPoints, "Copy selected points", shared ? !editor.boxedControls.empty() : !marks.empty());
        menu.addItem(Paste, "Paste", canPaste());
        menu.addSeparator();
        menu.addItem(Remove, "Delete selected points", shared ? !editor.boxedControls.empty() : !marks.empty());
        menu.addItem(Clear, "Remove curve", !shared && current() >= 0);
    }
    const auto anchor = tab.bounds.reduced(2.f, 0.f).toNearestInt();
    const auto options = PopupMenu::Options().withTargetComponent(&editor)
            .withTargetScreenArea(editor.localAreaToGlobal(anchor)).withMinimumWidth(anchor.getWidth());
    menu.showMenuAsync(options, [this, button, safe = Component::SafePointer<PresetMidiEditor>(&editor)](int id) {
        if (!safe || !id || !editor.tools->expressionMode()) {
            return;
        }
        if (button == Track) {
            track = id - 1;
            trackActive = true;
            reset();
            editor.clearControlGesture();
            editor.selectedControl = editor.hoveredControl = -1;
            editor.resized();
        } else if (button == More && curve({ primary(), id })) {
            select(primary(), id);
        } else if (button == Visibility) {
            view = (View) (id - 1);
        } else if (button == Voice && editor.isNoteSelected(id - 1)) {
            select(id - 1, current());
        } else if (button == Add) {
            add(id);
        } else if (button == Edit) {
            command((Command) id);
        }
        if (safe) {
            safe->repaint();
        }
    });
}

}
