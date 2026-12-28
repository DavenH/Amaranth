#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

class Mesh;
class Vertex;

// A quiet ordered point-membership delta. The host resolves a durable Mesh for
// each replay and owns selection, history admission and render preparation.
class PointListMutation final {
public:
    enum class Kind { Append, Erase, ReplaceRange };

    struct Entry {
        int index {};
        Vertex* vertex {};
    };

    static std::optional<PointListMutation> prepareAppend(const Mesh& mesh, std::unique_ptr<Vertex> vertex);
    static std::optional<PointListMutation> prepareErase(const Mesh& mesh, const std::vector<Vertex*>& selected);
    // Original pencil ordering: remove [phaseStart, phaseEnd), retain stable
    // survivors, then append replacements in their supplied order.
    static std::optional<PointListMutation> prepareReplaceRange(
            const Mesh& mesh, float phaseStart, float phaseEnd, std::vector<std::unique_ptr<Vertex>> replacements);

    ~PointListMutation();
    PointListMutation(PointListMutation&& other) noexcept;
    PointListMutation& operator=(PointListMutation&& other) noexcept;
    PointListMutation(const PointListMutation&) = delete;
    PointListMutation& operator=(const PointListMutation&) = delete;

    Kind kind() const { return mutationKind; }
    const std::vector<Entry>& affected() const;
    const std::vector<Entry>& inserted() const { return added.entries; }
    bool applied() const { return appliedState; }
    bool isApplied(const Mesh& mesh) const;

    // Preparation does not edit the mesh. The first redo applies the command;
    // later undo/redo retain point identity and its original durable ordering.
    bool redo(Mesh& mesh);
    bool undo(Mesh& mesh);
    bool canRedo(const Mesh& mesh) const;
    bool canUndo(const Mesh& mesh) const;

private:
    struct Points {
        std::vector<Entry> entries;
        // Exactly the absent points are owned here. Attached points remain
        // mesh-owned, including when the command is abandoned.
        std::vector<std::unique_ptr<Vertex>> detached;

        bool canInsert() const;
        bool canErase(const Mesh& mesh) const;
        void insert(Mesh& mesh);
        void erase(Mesh& mesh);
    };

    PointListMutation(Kind kind, std::size_t originalCount, Points removed, Points added);
    bool canWrite(const Mesh& mesh, bool forward) const;
    bool write(Mesh& mesh, bool forward);

    Kind mutationKind;
    std::size_t originalCount;
    Points removed;
    Points added;
    bool appliedState {};
};
