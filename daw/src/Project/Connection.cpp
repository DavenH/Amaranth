#include "Project/Connection.h"
#include "Project/Kit.h"

namespace Daw {

using namespace juce;

Tree Connection::peer(Tree slot) {
    return find(slot.getParent().getParent(), slot["peerId"]);
}

bool Connection::available(Tree track, Tree slot) {
    const int lane = slot.getProperty("sourceLane", -1);
    return track.hasType("track") && (lane == -1 || (isPositiveAndBelow(lane, Kit::size)
            && (bool) track["studioKit"] && !instrumentSlot(track).isValid()));
}

String Connection::label(Tree slot) {
    auto track = peer(slot);
    const int lane = slot.getProperty("sourceLane", -1);
    if (!available(track, slot)) {
        return "Missing";
    }
    return track["name"].toString() + (lane >= 0 ? juce::String::fromUTF8(" · ") + String(Kit::names[lane]) : String());
}

double Connection::value(Tree slot, Control c) {
    return slot.getProperty(c.key, c.initial);
}

int Connection::division(double ms, double bpm) {
    const double beats = ms * bpm / 60000.;
    return 1 << (2 - jlimit(-3, 1, roundToInt(std::log2(beats))));
}

double Connection::releaseMs(Tree slot, double bpm) {
    const double ms = value(slot, release);
    if (!(bool) slot["sync"]) {
        return ms;
    }
    return 240000. / (bpm * division(ms, bpm));
}

static bool validSettings(Tree slot) {
    for (auto c : Connection::controls) {
        const auto v = slot.getProperty(c.key, c.initial);
        if (!(v.isInt() || v.isInt64() || v.isDouble()) || !((double) v >= c.low && (double) v <= c.high)) {
            return false;
        }
    }
    const auto lane = slot.getProperty("sourceLane", -1);
    return (lane.isInt() || lane.isInt64()) && (int64) lane >= -1 && (int64) lane < Kit::size
            && ((int) lane < 0 || (!Connection::send(slot) && !(bool) slot["post"]))
            && slot.getProperty("post", false).isBool() && slot.getProperty("sync", false).isBool();
}

Result Connection::validate(Tree project) {
    std::map<String, std::vector<String>> edges;
    std::map<String, int> incoming;
    for (auto track : project) {
        if ((bool) track["room"] && (!track.hasType("track") || (bool) track["audio"]
                || (bool) track["studioKit"] || instrumentSlot(track).isValid())) {
            return Result::fail("Invalid Room return");
        }
        for (auto slot : track) {
            if (!native(slot)) {
                continue;
            }
            auto other = peer(slot);
            if (!track.hasType("track") || !slot.hasType("effect") || slot.hasProperty("plugin")
                    || slot.getNumChildren() || !slot["peerId"].isString() || slot["peerId"].toString().isEmpty()
                    || (!send(slot) && !link(slot) && slot["connection"] != "duck") || !validSettings(slot)
                    || (other.isValid() && (!other.hasType("track") || (send(slot) && !(bool) other["room"])))) {
                return Result::fail("Invalid channel connection");
            }
            const String from = send(slot) ? track["id"] : slot["peerId"];
            const String to = send(slot) ? slot["peerId"] : track["id"];
            edges[from].push_back(to);
            incoming.try_emplace(from, 0);
            ++incoming[to];
        }
    }
    std::vector<String> ready;
    for (auto& [id, count] : incoming) {
        if (!count) {
            ready.push_back(id);
        }
    }
    size_t visited = 0;
    while (!ready.empty()) {
        auto id = ready.back();
        ready.pop_back();
        ++visited;
        for (const auto& next : edges[id]) {
            if (!--incoming[next]) {
                ready.push_back(next);
            }
        }
    }
    return visited == incoming.size() ? Result::ok() : Result::fail("This connection would create feedback");
}

Result Connection::edit(Tree track, Tree slot, const String& id, const var& cmd, UndoManager& undo) {
    auto root = track.getParent();
    if (!slot.isValid()) {
        const auto kind = cmd["connection"];
        slot = Tree("effect", { { "connection", kind }, { "id", id },
                { "name", kind == "send" ? "Room" : kind == "link" ? "Gain" : "Ducker" },
                { "post", kind == "send" } });
        track.appendChild(slot, &undo);
    }
    if (!native(slot)) {
        return Result::fail("Choose a channel connection");
    }
    if (send(slot) && !cmd.hasProperty("peerId") && (!slot.hasProperty("peerId") || (bool) cmd["createRoom"])) {
        auto room = root.getChildWithProperty("room", true);
        if (!room.isValid()) {
            room = Tree("track", { { "id", Uuid().toString() }, { "name", "Room" }, { "room", true } });
            root.appendChild(room, &undo);
        }
        slot.setProperty("peerId", room["id"], &undo);
    }
    for (auto key : { "peerId", "sourceLane", "post", "sync" }) {
        if (cmd.hasProperty(key)) {
            slot.setProperty(key, cmd[key], &undo);
        }
    }
    if ((cmd.hasProperty("peerId") || cmd.hasProperty("sourceLane") || cmd.hasProperty("connection"))
            && !available(peer(slot), slot)) {
        return Result::fail("Choose an existing channel or kit lane");
    }
    for (auto c : controls) {
        if (cmd.hasProperty(c.key)) {
            slot.setProperty(c.key, cmd[c.key], &undo);
        }
    }
    return validSettings(slot) ? Result::ok() : Result::fail("Invalid tap or connection value");
}

}
