#include "UI/Workspace.h"
#include "UI/ConnectionPanel.h"
#include "Project/Kit.h"

namespace Daw {

using namespace juce;

void Workspace::openEffect(Tree slot) {
    if (Connection::native(slot)) {
        connections->open(slot);
    } else {
        send(object({ { "type", "openPluginEditor" }, { "slotId", slot["id"] } }));
    }
}

void Workspace::connectChannel(Tree track, String kind, Tree peer, int lane, Tree slot, int index) {
    auto cmd = object({ { "type", slot.isValid() ? "setConnection" : "addConnection" },
            { "trackId", track["id"] }, { "connection", kind }, { "sourceLane", lane } });
    auto& fields = *cmd.getDynamicObject();
    if (peer.isValid()) {
        fields.setProperty("peerId", peer["id"]);
    } else if (kind == "send") {
        fields.setProperty("createRoom", true);
    }
    if (slot.isValid()) {
        fields.setProperty("slotId", slot["id"]);
    } else if (index >= 0) {
        fields.setProperty("insertIndex", index);
    }
    if (lane >= 0) {
        fields.setProperty("post", false);
    }
    const String id = send(cmd)["id"];
    if (id.isNotEmpty()) {
        connections->open(find(track, id));
    }
}

PopupMenu Workspace::sourceMenu(Tree track, String kind, Tree slot, int index) {
    PopupMenu items;
    for (auto peer : tracks) {
        if (peer == track || (kind == "send" && !(bool) peer["room"])) {
            continue;
        }
        const auto name = peer["name"].toString();
        auto add = [&](PopupMenu& menu, String label, int lane) {
            const bool current = peer["id"] == slot["peerId"] && lane == (int) slot.getProperty("sourceLane", -1);
            menu.addItem(label, true, current, [this, track, kind, peer, lane, slot, index] {
                connectChannel(track, kind, peer, lane, slot, index);
            });
        };
        if ((bool) peer["studioKit"] && !instrumentSlot(peer).isValid()) {
            PopupMenu kit;
            add(kit, "Entire kit", -1);
            kit.addSeparator();
            for (int lane = 0; lane < Kit::size; ++lane) {
                add(kit, Kit::names[lane], lane);
            }
            items.addSubMenu(name, kit);
        } else {
            add(items, name, -1);
        }
    }
    if (kind == "send" && !items.getNumItems() && !(bool) track["room"]) {
        items.addItem("Create Room return", [this, track, slot, index] {
            connectChannel(track, "send", {}, -1, slot, index);
        });
    }
    if (!items.getNumItems()) {
        items.addItem(1, "Add another track first", false);
    }
    return items;
}

void Workspace::addConnections(PopupMenu& items, Tree track, int index) {
    if (!track.hasType("track")) {
        return;
    }
    items.addSubMenu("Ducker", sourceMenu(track, "duck", {}, index));
    items.addSubMenu("Link gain", sourceMenu(track, "link", {}, index));
    if (!(bool) track["room"]) {
        items.addItem("Send to Room", [this, track, index] {
            connectChannel(track, "send", {}, -1, {}, index);
        });
    }
    items.addSeparator();
}

void Workspace::pickSource(Tree slot, Point<int> at) {
    auto items = sourceMenu(slot.getParent(), slot["connection"], slot, -1);
    menu(items, at);
}

}
