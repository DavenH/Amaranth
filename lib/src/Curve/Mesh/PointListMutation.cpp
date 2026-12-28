#include <unordered_set>
#include <utility>

#include "Mesh.h"
#include "PointListMutation.h"
#include "Vertex.h"

PointListMutation::PointListMutation(Kind kind, std::size_t originalCount, Points removed, Points added) :
        mutationKind  (kind)
    ,   originalCount (originalCount)
    ,   removed       (std::move(removed))
    ,   added         (std::move(added)) {
}

PointListMutation::~PointListMutation() = default;
PointListMutation::PointListMutation(PointListMutation&& other) noexcept = default;
PointListMutation& PointListMutation::operator=(PointListMutation&& other) noexcept = default;

std::optional<PointListMutation> PointListMutation::prepareAppend(const Mesh& mesh, std::unique_ptr<Vertex> vertex) {
    if (!mesh.getCubes().empty() || vertex == nullptr || !vertex->unattached()) {
        return std::nullopt;
    }
    Points added;
    added.entries.push_back({ mesh.getNumVerts(), vertex.get() });
    added.detached.push_back(std::move(vertex));
    return PointListMutation(Kind::Append, mesh.getVerts().size(), {}, std::move(added));
}

std::optional<PointListMutation> PointListMutation::prepareErase(const Mesh& mesh, const std::vector<Vertex*>& selected) {
    if (!mesh.getCubes().empty() || selected.empty() || selected.size() > mesh.getVerts().size()) {
        return std::nullopt;
    }
    std::unordered_set<Vertex*> requested;
    requested.reserve(selected.size());
    for (auto* vertex : selected) {
        if (vertex == nullptr || !requested.insert(vertex).second) {
            return std::nullopt;
        }
    }
    Points removed;
    removed.entries.reserve(selected.size());
    for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
        auto* vertex = mesh.getVerts()[index];
        if (requested.find(vertex) != requested.end()) {
            if (!vertex->unattached()) {
                return std::nullopt;
            }
            removed.entries.push_back({ static_cast<int>(index), vertex });
        }
    }
    if (removed.entries.size() != selected.size()) {
        return std::nullopt;
    }
    removed.detached.resize(removed.entries.size());
    return PointListMutation(Kind::Erase, mesh.getVerts().size(), std::move(removed), {});
}

std::optional<PointListMutation> PointListMutation::prepareReplaceRange(
        const Mesh& mesh, float phaseStart, float phaseEnd, std::vector<std::unique_ptr<Vertex>> replacements) {
    if (!mesh.getCubes().empty() || !(phaseStart < phaseEnd) || replacements.empty()) {
        return std::nullopt;
    }
    Points removed;
    for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
        auto* vertex = mesh.getVerts()[index];
        const float phase = vertex->values[Vertex::Phase];
        if (phase >= phaseStart && phase < phaseEnd) {
            if (!vertex->unattached()) {
                return std::nullopt;
            }
            removed.entries.push_back({ static_cast<int>(index), vertex });
        }
    }
    removed.detached.resize(removed.entries.size());
    Points added;
    added.entries.reserve(replacements.size());
    const auto first = mesh.getVerts().size() - removed.entries.size();
    for (std::size_t index = 0; index < replacements.size(); ++index) {
        const auto& vertex = replacements[index];
        if (vertex == nullptr || !vertex->unattached()) {
            return std::nullopt;
        }
        added.entries.push_back({ static_cast<int>(first + index), vertex.get() });
    }
    added.detached = std::move(replacements);
    return PointListMutation(Kind::ReplaceRange, mesh.getVerts().size(), std::move(removed), std::move(added));
}

const std::vector<PointListMutation::Entry>& PointListMutation::affected() const {
    return mutationKind == Kind::Append ? added.entries : removed.entries;
}

bool PointListMutation::Points::canInsert() const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (detached[index].get() != entries[index].vertex || !entries[index].vertex->unattached()) {
            return false;
        }
    }
    return true;
}

bool PointListMutation::Points::canErase(const Mesh& mesh) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const auto& entry = entries[index];
        if (static_cast<std::size_t>(entry.index) >= mesh.getVerts().size()
                || mesh.getVerts()[static_cast<std::size_t>(entry.index)] != entry.vertex
                || detached[index] != nullptr || !entry.vertex->unattached()) {
            return false;
        }
    }
    return true;
}

void PointListMutation::Points::insert(Mesh& mesh) {
    if (entries.empty()) {
        return;
    }
    auto& vertices = mesh.getVerts();
    if (static_cast<std::size_t>(entries.front().index) == vertices.size()) {
        for (auto& vertex : detached) {
            mesh.addVertex(vertex.get());
            vertex.release();
        }
        return;
    }
    std::size_t source = vertices.size();
    std::size_t affected = entries.size();
    vertices.resize(source + affected);
    for (std::size_t destination = vertices.size(); destination > 0;) {
        --destination;
        if (affected > 0 && static_cast<std::size_t>(entries[affected - 1].index) == destination) {
            vertices[destination] = detached[--affected].release();
        } else {
            vertices[destination] = vertices[--source];
        }
    }
}

void PointListMutation::Points::erase(Mesh& mesh) {
    if (entries.empty()) {
        return;
    }
    auto& vertices = mesh.getVerts();
    if (static_cast<std::size_t>(entries.front().index) == vertices.size() - entries.size()) {
        for (std::size_t index = 0; index < entries.size(); ++index) {
            detached[index].reset(vertices[static_cast<std::size_t>(entries[index].index)]);
        }
        vertices.resize(vertices.size() - entries.size());
        return;
    }
    std::size_t destination {};
    std::size_t affected {};
    for (std::size_t source = 0; source < vertices.size(); ++source) {
        if (affected < entries.size() && static_cast<std::size_t>(entries[affected].index) == source) {
            detached[affected++].reset(vertices[source]);
        } else {
            vertices[destination++] = vertices[source];
        }
    }
    vertices.resize(destination);
}

bool PointListMutation::canWrite(const Mesh& mesh, bool forward) const {
    const auto resultCount = originalCount - removed.entries.size() + added.entries.size();
    const auto expectedCount = forward ? originalCount : resultCount;
    const auto& outgoing = forward ? removed : added;
    const auto& incoming = forward ? added : removed;
    return mesh.getCubes().empty() && mesh.getVerts().size() == expectedCount
            && outgoing.canErase(mesh) && incoming.canInsert();
}

bool PointListMutation::write(Mesh& mesh, bool forward) {
    if (!canWrite(mesh, forward)) {
        return false;
    }
    auto& outgoing = forward ? removed : added;
    auto& incoming = forward ? added : removed;
    auto& vertices = mesh.getVerts();
    if (incoming.entries.size() > 1 || !outgoing.entries.empty()) {
        vertices.reserve(vertices.size() - outgoing.entries.size() + incoming.entries.size());
    }
    outgoing.erase(mesh);
    incoming.insert(mesh);
    return true;
}

bool PointListMutation::redo(Mesh& mesh) {
    if (appliedState || !write(mesh, true)) {
        return false;
    }
    appliedState = true;
    return true;
}

bool PointListMutation::undo(Mesh& mesh) {
    if (!appliedState || !write(mesh, false)) {
        return false;
    }
    appliedState = false;
    return true;
}

bool PointListMutation::isApplied(const Mesh& mesh) const { return canUndo(mesh); }
bool PointListMutation::canRedo(const Mesh& mesh) const { return !appliedState && canWrite(mesh, true); }
bool PointListMutation::canUndo(const Mesh& mesh) const { return appliedState && canWrite(mesh, false); }
