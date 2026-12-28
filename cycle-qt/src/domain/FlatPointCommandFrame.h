#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include <App/MeshLibrary.h>

#include "FlatPointSource.h"
#include "SessionHistory.h"

namespace CycleQt {

class FlatPointEditor;
class VertexInspector;

// One lifetime/history/input receipt around mesh commands for a flat editor.
// Concrete hosts retain chooser operations and source completion policy.
class FlatPointCommandFrame final {
    struct Lifetime;

public:
    using Target = MeshLibrary::LayerTarget;
    using Changed = std::function<void(const FlatPointSource::Change&)>;

    class Receipt final {
    public:
        bool alive() const;
        bool valid() const;
        bool current(const Target& target) const;
        bool before(const Target& target, const Mesh& mesh, bool retainVertices);
        void written(const Target& target, const Mesh& mesh);
        void selection(const Target& target);
        bool prepared(const Target& target);
        bool bound(const Target& target);
        void abort();

    private:
        friend class FlatPointCommandFrame;
        Receipt(std::shared_ptr<Lifetime> lifetime, SessionHistory& history);
        FlatPointCommandFrame* owner() const;
        bool finishInput();
        bool finish(const Target& target, bool adoptPrepared);

        std::shared_ptr<Lifetime> lifetime;
        SessionHistory::Operation operation;
        std::uint64_t inputTicket {};
    };

    FlatPointCommandFrame(MeshLibrary& library, SessionHistory& history, VertexInspector& inspector);
    ~FlatPointCommandFrame();
    FlatPointCommandFrame(const FlatPointCommandFrame&) = delete;
    FlatPointCommandFrame& operator=(const FlatPointCommandFrame&) = delete;

    void bindEditor(FlatPointEditor& value);
    void shutdown();
    std::function<bool()> captureLifetime() const;
    Changed guardChanges(Changed changed) const;
    std::shared_ptr<Receipt> begin();

private:
    MeshLibrary& library;
    SessionHistory& history;
    VertexInspector& inspector;
    std::shared_ptr<Lifetime> lifetime;
    FlatPointEditor* editor {};
};

}
