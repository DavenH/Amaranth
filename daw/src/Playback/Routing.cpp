#include "Playback/ChannelLink.h"
#include "Playback/Engine.h"
#include "Project/Connection.h"

namespace Daw {

using namespace juce;

// Keep the same instrument graph when a second track starts sharing a
// plugin. Shared output pairs each have their own inserts in the mix graph.
void Engine::placeInstruments(Tree root) {
    for (auto track : root) {
        auto slot = instrumentSlot(track);
        if (!slot.isValid()) {
            continue;
        }
        const String id = slot["id"];
        auto& source = placement[id];
        if (!source.node) {
            auto child = std::make_unique<InstrumentGraph>();
            child->setPlayHead(this);
            source.graph = child.get();
            source.node = graph.addNode(std::move(child), {}, Graph::UpdateKind::none);
        }
        if (track.hasProperty("instrumentId")) {
            continue;
        }
        for (auto effect : track) {
            if (Connection::native(effect) && !Connection::send(effect)) {
                break;
            }
            if (effect.hasType("effect") && effect.hasProperty("plugin")) {
                placement[effect["id"]] = source;
            }
        }
    }
}

Engine::Graph& Engine::graphFor(Tree slot) {
    const auto it = placement.find(slot["id"]);
    return it == placement.end() ? graph : *it->second.graph;
}

void Engine::rebuildRouting(bool prepare) {
    connectEdges();
    // Reused instruments may have new inserts. Publish their updated
    // latency before JUCE builds the compensated mix.
    if (!offline) {
        for (const auto& [id, type] : instruments) {
            placement.at(id).graph->rebuild();
        }
    }
    if (prepare) {
        graph.prepareToPlay(rate, block);
    }
    graph.rebuild();
    graphDelay = latency();
}

ChannelLink* Engine::connection(const String& id) const {
    auto it = edges.find(id);
    return it == edges.end() ? nullptr : it->second.processor;
}

// A detached engine can accept a new schedule without rebuilding its graph.
// Compare slots in routing order, including their captured processor bytes.
static bool sameRouting(Tree a, Tree b) {
    if (a.getType() != b.getType()) {
        return false;
    }
    for (auto key : { "id", "audio", "room", "studioKit", "instrumentId", "channel", "outputPair" }) {
        if (a[key] != b[key]) {
            return false;
        }
    }
    // Parameter automation can leave a processor at a different value from
    // its captured state. Start with a fresh instance on either side of it.
    const auto nextSlot = [](Tree track, int& index) {
        while (index < track.getNumChildren()) {
            auto child = track.getChild(index++);
            if (!child.hasType("clip") || isParameterLane(laneOf(child))) {
                return child;
            }
        }
        return Tree();
    };
    int left = 0, right = 0;
    for (;;) {
        const auto x = nextSlot(a, left);
        const auto y = nextSlot(b, right);
        if (!x.isValid() || !y.isValid()) {
            return x == y;
        }
        if (x.hasType("clip") || !x.isEquivalentTo(y)) {
            return false;
        }
    }
}

bool Engine::refreshDetachedPreview(Tree root) {
    if (loadedProject.getNumChildren() != root.getNumChildren() || failedHelper().isNotEmpty()) {
        return false;
    }
    for (int i = 0; i < root.getNumChildren(); ++i) {
        if (!sameRouting(loadedProject.getChild(i), root.getChild(i))) {
            return false;
        }
    }
    for (auto& [id, edge] : edges) {
        edge.slot = find(find(root, edge.slot.getParent()["id"]), id);
    }
    graph.reset();
    loadedProject = root;
    refresh(root);
    return errors.isEmpty();
}

void Engine::indexTaps(Tree root) {
    kitTaps.clear();
    postTaps.clear();
    for (auto track : root) {
        for (auto slot : track) {
            if (!Connection::native(slot)) {
                continue;
            }
            if ((int) slot.getProperty("sourceLane", -1) >= 0) {
                kitTaps.insert(slot["peerId"]);
            } else if ((bool) slot["post"]) {
                postTaps.insert(Connection::send(slot) ? track["id"] : slot["peerId"]);
            }
        }
    }
}

void Engine::connectEdges() {
    std::map<String, const Chain*> byId;
    for (const auto& chain : chains) {
        if (chain.owner == &graph) {
            byId.emplace(chain.id, &chain);
        }
    }
    for (const auto& [id, edge] : edges) {
        const auto slot = edge.slot;
        const bool send = Connection::send(slot);
        auto owner = byId.find(slot.getParent()["id"]);
        auto it = byId.find(slot["peerId"]);
        if (it == byId.end() || owner == byId.end()) {
            continue;
        }
        const auto* source = send ? owner->second : it->second;
        const int lane = slot.getProperty("sourceLane", -1);
        if (lane >= 0) {
            if (kits.count(source->id)) {
                stereo(source->input, edge.node, 2 + 2 * lane, 2);
            }
        } else if ((bool) slot["post"]) {
            // The second pair carries the post-fader signal before solo isolation.
            stereo(source->output, edge.node, 2, send ? 0 : 2);
        } else {
            stereo(source->tap, edge.node, source->tapChannel, send ? 0 : 2);
        }
        if (send) {
            stereo(edge.node, it->second->input);
        }
    }
}

void Engine::refreshEdges(Tree root, bool solo, const ProjectChanges* changes) {
    for (const auto& [id, edge] : edges) {
        const auto slot = edge.slot;
        const String ownerId = slot.getParent()["id"];
        const String peerId = slot["peerId"];
        if (changes && !changes->tempo && !changes->solo && !changes->tracks.count(ownerId)
                && !changes->tracks.count(peerId)) {
            continue;
        }
        const auto other = Connection::peer(slot);
        const bool send = Connection::send(slot);
        const auto source = send ? slot.getParent() : other;
        const bool excluded = send && solo && !(bool) source["solo"] && !(bool) other["solo"];
        edge.processor->silent = excluded || !other.isValid() || (bool) source["mute"];
        edge.processor->configure(slot, rate, root["tempo"]);
    }
}

}
