#include <algorithm>

#include "UI/HistoryChange.h"
#include "Midi/ControlCurveView.h"
#include "Midi/MidiPatternMiniMap.h"
#include "Project/Connection.h"
#include "Project/Kit.h"
#include "UI/Palette.h"
#include "UI/TrackHeader.h"

namespace Daw {

using namespace juce;

namespace {

using Changes = std::vector<HistoryChange>;
using Display = HistoryChange::Display;

String decimal(double value) {
    return String(value, 4).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
}

String caption(const String& name, const String& detail) {
    return name.isEmpty() ? detail : name + String::fromUTF8(" · ") + detail;
}

String nodeName(const var& node) {
    if (node["kind"] == "kitSample" && isPositiveAndBelow((int) node["kitLane"], Kit::size)) {
        return Kit::names[(int) node["kitLane"]];
    }
    return node.getProperty("name", node["kind"]);
}

// Resolve references within each snapshot. Do not consult the live mixer.
struct Routing {
    std::map<String, String> names;
    std::map<String, int> positions;

    explicit Routing(const var& score) {
        const auto& tracks = score["children"];
        for (int i = 0; i < tracks.size(); ++i) {
            const auto& track = tracks[i];
            if (track.hasProperty("id")) {
                names.emplace(track["id"], nodeName(track));
            }
            Tree inserts;
            const auto& children = track["children"];
            for (int j = 0; j < children.size(); ++j) {
                const auto& child = children[j];
                if (child["kind"] == "instrument") {
                    names.emplace(child["id"], nodeName(child));
                } else if (child["kind"] == "effect") {
                    if (!inserts.isValid()) {
                        inserts = Tree("track");
                    }
                    inserts.appendChild(Tree("effect", { { "id", child["id"] },
                            { "insertIndex", child.getProperty("insertIndex", -1) } }), nullptr);
                }
            }
            if (inserts.isValid()) {
                int index = 0;
                for (auto slot : effectSlots(inserts)) {
                    ++index;
                    if (slot.isValid()) {
                        positions.emplace(slot["id"], index);
                    }
                }
            }
        }
    }

    String label(const var& id, int lane = -1) const {
        const auto it = names.find(id);
        const String name = it == names.end() ? String("None") : it->second;
        return isPositiveAndBelow(lane, Kit::size) ? caption(name, Kit::names[lane]) : name;
    }
};

struct Pair {
    Changes& changes;
    String subject;
    const var& a;
    const var& b;
    const Routing& from;
    const Routing& to;

    void text(const String& name, const String& left, const String& right) const {
        if (left != right) {
            changes.push_back({ subject, name, { left }, { right } });
        }
    }

    void flag(const char* key, const String& name) const {
        text(name, (bool) a[key] ? "On" : "Off", (bool) b[key] ? "On" : "Off");
    }

    void number(const char* key, const String& name, const String& unit = {}, double initial = 0.,
            Range<double> range = {}) const {
        const double left = a.getProperty(key, initial);
        const double right = b.getProperty(key, initial);
        if (left == right) {
            return;
        }
        const bool gain = String(key) == "gain";
        const auto format = [&](double v) -> HistoryChange::Value {
            if (String(key) == "pan") {
                return { v == 0. ? String("Centre") : decimal(std::abs(v) * 100.) + (v < 0. ? "% L" : "% R"), v };
            }
            return { (gain && v == (int) v ? String(v, 1) : decimal(v)) + unit, v };
        };
        changes.push_back({ subject, name, format(left), format(right),
                gain ? Display::Gain : range.isEmpty() ? Display::Text : Display::Slider, range });
    }

    void placement() const {
        const auto value = [](const var& clip) -> HistoryChange::Value {
            const double start = clip["startBeat"];
            return { decimal(start) + (start == 1. ? " beat" : " beats"), start, {}, {}, clip["lengthBeats"] };
        };
        const auto left = value(a);
        const auto right = value(b);
        if (left.number != right.number) {
            const auto end = jmax(left.number + left.length, right.number + right.length);
            changes.push_back({ subject, "Clip position", left, right, Display::Placement, { 0., end } });
        }
    }

    void automation() const {
        const auto& left = a["cc"];
        const auto& right = b["cc"];
        if (JSONUtils::deepEqual(left, right)) {
            return;
        }
        // One second per beat keeps the two clip previews on the same time scale.
        const auto length = jmax((double) a["lengthBeats"], (double) b["lengthBeats"]);
        const auto preview = [&](const var& events) -> HistoryChange::Value {
            auto curve = phrase(Tree("clip", { { "lengthBeats", length }, { "cc", events } }), 60.);
            auto& points = curve.controls;
            std::stable_sort(points.begin(), points.end(), [](const auto& x, const auto& y) {
                return x.timeSeconds < y.timeSeconds;
            });
            const auto label = points.size() == 1 ? "Value " + String(points.front().value)
                    : String((int) points.size()) + " points";
            return { label, 0., std::make_shared<Phrase>(std::move(curve)) };
        };
        auto first = preview(left);
        auto last = preview(right);
        const auto& x = first.curve->controls;
        const auto& y = last.curve->controls;
        if (!std::equal(x.begin(), x.end(), y.begin(), y.end(), Amaranth::ControlCurve::samePoint)) {
            changes.push_back({ subject, "Automation", std::move(first), std::move(last), Display::Automation });
        }
    }

    void compareChildren() const;

    void compare() const {
        const String kind = a["kind"];
        text(kind == "kitSample" ? "Sample" : "Name", a["name"], b["name"]);
        if (kind == "project") {
            number("tempo", "Tempo", " BPM");
            number("pitchOffset", "Pitch", " semis", 0., { -pitchOffsetLimit, pitchOffsetLimit });
            flag("loop", "Loop");
            number("loopStart", "Loop start", " beats");
            number("loopEnd", "Loop end", " beats");
        } else if (kind == "track" || kind == "master") {
            number("gain", "Gain", " dB");
            number("pan", "Pan", {}, 0., { -1., 1. });
            flag("mute", "Mute");
            flag("solo", "Solo");
            flag("steps", "Steps");
            number("channel", "MIDI channel", {}, 1.);
            number("outputPair", "Stereo output", {}, 1.);
            if (a["instrumentId"] != b["instrumentId"]) {
                text("Shared instrument", from.label(a["instrumentId"]), to.label(b["instrumentId"]));
            }
            const auto colour = [](const var& v) { return v.toString().isEmpty() ? String("Default") : v.toString(); };
            text("Colour", colour(a["colour"]), colour(b["colour"]));
            for (int lane = 0; lane < Kit::size; ++lane) {
                for (auto key : { "kitMute", "kitSolo" }) {
                    const auto state = [&](const var& node) { return ((int) node[key] & (1 << lane)) ? "On" : "Off"; };
                    text(String(Kit::names[lane]) + (String(key) == "kitMute" ? " mute" : " solo"), state(a), state(b));
                }
            }
        } else if (kind == "clip" || kind == "kitSample") {
            number("gain", "Gain", " dB");
            placement();
            number("lengthBeats", "Length", " beats");
            number("offset", "Offset", " beats");
            number("offsetFrames", "Trim start", " frames");
            number("durationFrames", "Duration", " frames");
            number("rootNote", "Root note");
            number("swing", "Swing", "%", 50., { 50., 75. });
            number("humanize", "Humanize", " ms", 0., { 0., 30. });
            automation();
        } else if (kind == "effect" || kind == "instrument") {
            flag("bypass", "Bypass");
            text("Settings", a.getProperty("pluginSetting", "Previous settings"),
                    b.getProperty("pluginSetting", "Previous settings"));
            if (kind == "effect") {
                const auto left = from.positions.find(a["id"]);
                const auto right = to.positions.find(b["id"]);
                if (left != from.positions.end() && right != to.positions.end()) {
                    text("Insert position", String(left->second), String(right->second));
                }
            }
            text("Build", a.hasProperty("pinnedBuild") ? "Pinned" : "Latest",
                    b.hasProperty("pinnedBuild") ? "Pinned" : "Latest");
            if (a.hasProperty("connection")) {
                if (a["peerId"] != b["peerId"] || a["sourceLane"] != b["sourceLane"]) {
                    text(a["connection"] == "send" ? "Destination" : "Source",
                            from.label(a["peerId"], a.getProperty("sourceLane", -1)),
                            to.label(b["peerId"], b.getProperty("sourceLane", -1)));
                }
                for (auto control : Connection::controls) {
                    number(control.key, control.label, control.unit, control.initial, { control.low, control.high });
                }
                flag("post", "Post-fader");
                flag("sync", "Sync");
            }
        }
        if (a.hasProperty("children") || b.hasProperty("children")) {
            compareChildren();
        }
    }
};

String identity(const var& node) {
    const auto kind = node["kind"].toString();
    return kind + "/" + (kind == "kitSample" ? node["kitLane"] : node["id"]).toString();
}

void Pair::compareChildren() const {
    const auto parent = a["kind"] == "project" ? String() : subject;
    std::map<String, var> other;
    if (const auto* children = b["children"].getArray()) {
        for (const auto& child : *children) {
            other.emplace(identity(child), child);
        }
    }
    const auto structure = [&](const var& child, bool added) {
        const auto kind = child["kind"].toString();
        const auto label = kind == "kitSample" ? nodeName(child) + " sample"
                : kind.substring(0, 1).toUpperCase() + kind.substring(1);
        const String name = child.getProperty("name", label);
        const auto action = kind == "kitSample" ? label : label + (added ? " added" : " removed");
        const String empty = kind == "kitSample" ? "Default" : "None";
        changes.push_back({ subject, action, { added ? empty : name }, { added ? name : empty } });
    };
    if (const auto* children = a["children"].getArray()) {
        for (const auto& child : *children) {
            const auto it = other.find(identity(child));
            if (it == other.end()) {
                structure(child, false);
                continue;
            }
            const auto& next = it->second;
            const auto name = next["kind"] == "clip" ? nodeName(next) + " on " + parent : caption(parent, nodeName(next));
            if (next["kind"] == "clip" && child["patternId"] != next["patternId"]) {
                auto left = HistoryChange::linkedClips(a, child);
                auto right = HistoryChange::linkedClips(b, next);
                if (left.text != right.text || left.detail != right.detail) {
                    changes.push_back({ name, "Linked clips", std::move(left), std::move(right) });
                }
            }
            Pair { changes, name, child, next, from, to }.compare();
            other.erase(it);
        }
    }
    if (!other.empty()) {
        for (const auto& child : *b["children"].getArray()) {
            if (other.count(identity(child))) {
                structure(child, true);
            }
        }
    }
}

}

HistoryChange::Value HistoryChange::linkedClips(const var& track, const var& clip) {
    std::vector<double> starts;
    for (const auto& other : *track["children"].getArray()) {
        if (other["id"] == clip["id"] || (clip.hasProperty("patternId") && other["patternId"] == clip["patternId"])) {
            starts.push_back(other["startBeat"]);
        }
    }
    std::sort(starts.begin(), starts.end());
    StringArray bars;
    for (double beat : starts) {
        bars.add(String(1 + (int) (beat / 4.)));
    }
    const bool single = starts.size() == 1;
    return { single ? String("Only this clip") : String((int) starts.size()) + " clips share edits",
            0., {}, (single ? "Bar " : "Bars ") + bars.joinIntoString(", ") };
}

std::vector<HistoryChange> HistoryChange::compare(const var& before, const var& after) {
    Changes changes;
    if (before.isObject() && after.isObject()) {
        const Routing from(before), to(after);
        Pair { changes, "Project", before, after, from, to }.compare();
    }
    return changes;
}

void HistoryChange::paint(Graphics& g, const Theme& theme, Rectangle<int> area) const {
    const int height = display == Display::Gain || display == Display::Automation ? 156 : 84;
    auto body = area.withSizeKeepingCentre(area.getWidth(), jmin(height, area.getHeight() - 8));
    g.setColour(theme.border);
    g.drawVerticalLine(body.getCentreX(), (float) body.getY(), (float) body.getBottom());
    const auto draw = [&](Rectangle<int> side, const Value& value, Colour tint) {
        auto text = side.reduced(16, 0);
        if (display != Display::Text) {
            text = side.removeFromBottom(32);
            const auto centre = side.getCentre().toFloat();
            if (display == Display::Gain) {
                const float radius = jmin(46.f, side.getHeight() * .4f);
                TrackHeader::paintGainDial(g, centre, radius, theme, tint, value.number, false);
            } else if (display == Display::Placement) {
                const auto lane = side.toFloat().withSizeKeepingCentre(side.getWidth() * .76f, 24.f);
                const auto scale = lane.getWidth() / range.getLength();
                const float width = jmax(2.f, (float) (value.length * scale));
                const float start = jmin(lane.getRight() - width, lane.getX() + (float) (value.number * scale));
                const auto clip = lane.withX(start).withWidth(width);
                g.setColour(theme.surface);
                g.fillRect(lane);
                g.setColour(theme.border);
                g.drawRect(lane);
                g.setColour(theme.surface.interpolatedWith(tint, .28f));
                g.fillRect(clip);
                g.setColour(tint);
                g.fillRect(clip.withHeight(5.f));
                g.drawRect(clip);
            } else if (display == Display::Automation) {
                const auto bounds = side.toFloat().reduced(side.getWidth() * .1f, side.getHeight() * .14f);
                g.setColour(theme.border);
                g.drawRect(bounds);
                const auto& curve = *value.curve;
                if (!curve.controls.empty() && curve.durationSeconds > 0.) {
                    Amaranth::MidiPatternMiniMap::paintControls(g, curve, bounds, curve.controls.front().controller, tint);
                    g.setColour(tint);
                    for (const auto& point : curve.controls) {
                        const auto p = bounds.getRelativePoint((float) (point.timeSeconds / curve.durationSeconds),
                                1.f - point.value / 127.f);
                        g.fillEllipse(p.x - 3.f, p.y - 3.f, 6.f, 6.f);
                    }
                }
            } else {
                const auto rail = side.toFloat().withSizeKeepingCentre(jmin(264.f, side.getWidth() * .64f), 4.f);
                const auto x = [&](double v) {
                    return rail.getX() + rail.getWidth() * (float) ((v - range.getStart()) / range.getLength());
                };
                const float origin = x(range.clipValue(0.));
                const float pos = x(range.clipValue(value.number));
                g.setColour(theme.strongBorder);
                g.fillRoundedRectangle(rail, 2.f);
                g.fillRect(origin - .5f, centre.y - 9.f, 1.f, 18.f);
                g.setColour(tint);
                g.fillRect(jmin(origin, pos), rail.getY(), std::abs(pos - origin), rail.getHeight());
                paintFaderThumb(g, { pos, centre.y }, FaderAxis::Horizontal, theme, tint);
            }
        }
        if (value.detail.isNotEmpty()) {
            text = text.withSizeKeepingCentre(text.getWidth(), 54);
            g.setFont(FontOptions(16.f));
            g.setColour(theme.mutedText);
            g.drawText(value.detail, text.removeFromBottom(24), Justification::centred);
        }
        g.setColour(tint);
        g.setFont(FontOptions(17.f));
        g.drawFittedText(value.text, text, Justification::centred, 2);
    };
    const auto left = body.removeFromLeft(body.getWidth() / 2);
    draw(left, before, theme.periwinkle);
    draw(body, after, theme.master);
}

}
