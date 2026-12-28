#pragma once

#include <cstdint>

#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>
#include <Curve/GuideCurveTableDsp.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

class GuideCurveRuntime;
class Settings;

// The original GuideCurvePanel's selected FX role, shared by C1 and native views.
// Bulk guide tables, seeds and DSP remain owned by GuideCurveRuntime/Resources.
class GuideCurveGraphicSource final : public SingletonAccessor {
public:
    enum class Status { Ready, Empty, MissingMesh, SourceUnavailable };

    struct Publication {
        Rasterization::SnapshotView snapshot;
        MeshLibrary::LayerTarget target;
        GuideCurveTableParameters levels;
        Status status { Status::Empty };
        bool drawScales {};
    };

    struct Counts {
        std::uint64_t bindings {};
        std::uint64_t authoredUpdates {};
        std::uint64_t singleTables {};
    };

    GuideCurveGraphicSource(SingletonRepo* repo, juce::CriticalSection& audioGate);

    // C1 supplies this one role to EffectPanel and its existing update graph.
    FXRasterizer& rasterizer() { return selected; }
    Publication inspectCurrent() const;
    Publication preparedCurrent() const;
    Publication prepareCurrent();
    Publication prepareLayerSelection();
    Publication refreshBound();
    // C1 clears selection and refreshes dependency connections between this
    // binding step and its existing selected rasterizer update.
    FXRasterizer* bindSelected();
    // Chooser retirement clears borrowed ownership before raw notification,
    // leaving the one authored preparation to the domain's completed operation.
    void bindMesh(Mesh* mesh);
    bool isBoundTo(Mesh* mesh) const;
    Publication prepareSelectedTable();
    // History targets durable storage, independently of the current selection
    // or a borrowed chooser preview. Never rebind another Guide's FX role.
    bool prepareEditedTable(const MeshLibrary::LayerTarget& target, const Mesh* expected);
    Publication prepareAllTables();
    // Original effective-mesh callback: callers borrow only for this synchronous call.
    Publication bindAndUpdate(Mesh* mesh);
    void setParameterDetail(bool reduced);
    const Counts& counts() const { return work; }

private:
    Publication prepare(bool durable);
    Publication metadata() const;
    bool admitted(const Publication& publication) const;
    bool hasCurrentBinding() const;
    void bind(Mesh* mesh, const MeshLibrary::LayerTarget& target);
    void update(Publication& publication);

    MeshLibrary& library;
    GuideCurveRuntime& guides;
    Settings& settings;
    juce::CriticalSection& audioGate;
    mutable juce::CriticalSection renderGate;
    FXRasterizer selected;
    MeshLibrary::LayerTarget boundTarget;
    Mesh* boundMesh {};
    Counts work;
};
