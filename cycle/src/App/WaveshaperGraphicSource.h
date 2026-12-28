#pragma once

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

class Mesh;
class SingletonRepo;

// Authored point-list access to the existing Waveshaper owner. The owner retains
// its FX rasterizer, immutable products, transfer preparation and lock ordering.
class WaveshaperGraphicSource final {
public:
    struct Refresh {
        bool prepared {};
        bool globalRefresh {};
    };

    explicit WaveshaperGraphicSource(SingletonRepo& repo);

    void bindMesh(Mesh* mesh);
    void bindAndUpdate(Mesh* mesh);
    Rasterization::SnapshotView preparedCurrent() const;
    bool isCurrentActive() const;
    bool isBoundTo(const Mesh* expected) const;
    bool isPreparedDisplay(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    // Previews may be painted, but only the current durable mesh is editable.
    bool isPreparedBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    bool prepareBoundEdit(const MeshLibrary::LayerTarget& target, const Mesh* expected);
    // Retains the original postUpdate source/global decisions. Toolkit local
    // painting and dispatch consume these facts; no second DSP pass is added.
    Refresh postUpdate(const MeshLibrary::LayerTarget& target, const Mesh* expected);
    void setParameterDetail(bool reduced);

private:
    SingletonRepo& repo;
};
