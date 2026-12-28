#pragma once

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Design/Updating/UpdateType.h>

class Mesh;
class SingletonRepo;

// IR binding and preparation phases over the existing resource owner. Binding
// never certifies authored raw publication or deferred audio settlement.
class IrModellerGraphicSource final {
public:
    struct Refresh {
        bool bindingPrepared {};
        bool sourceIrRequested {};
    };

    explicit IrModellerGraphicSource(SingletonRepo& repo);

    // Pointer-only prebinding detaches catalog aliases without publishing.
    void bindMesh(Mesh* mesh);
    void bindAndUpdate(Mesh* mesh);
    Rasterization::SnapshotView preparedCurrent() const;
    bool isBoundToBoth(const Mesh* expected) const;
    bool isCurrentDisplayBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    bool isCurrentBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    bool prepareBoundEdit(const MeshLibrary::LayerTarget& target, const Mesh* expected);
    // Replay/scalar writes affect kernels only when the authored mesh is the
    // active source. A bound unused mesh remains an accepted authoring edit.
    bool prepareAuthoredEdit(const MeshLibrary::LayerTarget& target, const Mesh* expected);
    // The queued SourceIr phase updates authored raw only. Legal empty output
    // succeeds; graphic impulse and audio actions retain their original owners.
    bool prepareRaw(const MeshLibrary::LayerTarget& target);
    // Detail notifies the original role without certifying a new raw snapshot.
    bool prepareRaw(const MeshLibrary::LayerTarget& target, UpdateType type);
    Refresh postUpdate(const MeshLibrary::LayerTarget& target, const Mesh* expected);

private:
    SingletonRepo& repo;
};
