#pragma once

#include <optional>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Obj/MorphPosition.h>

class EnvRasterizer;
class EnvelopeMesh;
class Mesh;
class SingletonRepo;

namespace Rasterization {
    class Rasterizer;
}

// Serialized control-thread facade over the repository's graphical rasterizers.
// It owns no mesh, playback voice, guide table or frontend component.
class EnvelopeGraphicSource final {
public:
    enum class Status { Ready, Empty, MissingMesh, GuidesUnavailable, InvalidGroup };

    struct Duration {
        float voiceLengthSeconds {};
        int beats { 4 };
    };

    struct Publication {
        // Numeric storage is owning; legacy topology links must not cross the frontend boundary.
        Rasterization::SnapshotView snapshot;
        MeshLibrary::LayerTarget target;
        Status status { Status::InvalidGroup };
        int group { -1 };
        int layer { -1 };
        float loopStart { -1.f };
        float sustain { -1.f };
        float end { 1.f };
        bool envelope {};
        bool active {};
        bool bipolar {};
        bool logarithmic {};
        bool tempoSync {};
        bool dynamic {};
        bool global {};
        bool drawScales {};
        int scale { 1 };
        float effectiveScale { 1.f };
        Duration duration;
    };

    explicit EnvelopeGraphicSource(SingletonRepo& repo);

    int currentGroup() const;
    EnvRasterizer* envelopeRasterizer(int group) const;
    bool isCurrentActive() const;
    // Original E2/E3 authored mesh: typed graphical binding or effective WavePitch.
    // No enabled, numeric preparation or guide-readiness policy is applied.
    Mesh* authoredMesh(Mesh* wavePitchFallback = nullptr) const;

    // C1 startup configures dimensions only, preserving any existing mesh binding.
    Rasterization::Rasterizer* configureCurrent();
    // Constant work; retains the legacy WavePitch binding when no effective mesh exists.
    Rasterization::Rasterizer* bindCurrent();
    // C1 layer changes bind the typed current mesh, not a preview, without changing dimensions.
    void rebindCurrentLayerMesh();
    // Legacy restoration rebinds only Volume/Pitch/Scratch, without changing dimensions.
    void rebindCurrentMeshes();

    // Chooser binding is graphical only. Retirement supplies the captured role
    // before publishing the removal of its borrowed catalog mesh.
    void bindMesh(int group, EnvelopeMesh* mesh);
    bool isRoleBoundTo(int group, const Mesh* expectedMesh) const;
    // Original chooser update without extra morph pulls or noise/detail changes.
    // Its cross-point preparation retains the original inherent Time reset.
    Publication bindAndUpdate(const MeshLibrary::LayerTarget& target, EnvelopeMesh* mesh, Duration duration);
    // Completed effective binding only; never bind, prepare or inspect topology.
    std::optional<Publication> preparedBinding(const MeshLibrary::LayerTarget& target,
                                             const Mesh* expectedMesh, Duration duration) const;

    // Resolve graphical targets locally; audio smoothing and voices are untouched.
    // Existing resolution/depth/override flags and playback mode are preserved.
    // Cost is bounded by the selected mesh and its prepared render product.
    Publication prepareCrossSection(MorphPosition position, Duration duration);
    // Original local edit update of the already-bound selected role. Admission
    // belongs to the caller; never binds, configures morph or resets noise.
    Publication prepareBoundEdit(const Mesh* expectedMesh, Duration duration);
    bool isBoundTo(const Mesh* expectedMesh) const;
    void setParameterDetail(bool reduced);
    // Borrow only during a quiet admitted call; no preparation or sample copy.
    Rasterization::SamplerView samplerCurrent() const;

    // Capture only after the current binding has been prepared. Refreshes metadata and
    // checks selected guide dependencies, but never binds, rasterizes or copies samples.
    // Retain the returned value for paint/resize/pan/zoom.
    Publication snapshotCurrent(Duration duration) const;

    // O(1) last-prepared read under C1's binding/preparation and render-lock lifecycle.
    // Ready describes the published numeric product, not current source/guide readiness.
    // No guide access, topology traversal, binding or preparation; strict callers use the APIs above.
    Publication preparedCurrent(Duration duration) const;

    // O(1) display-only refresh, retaining the certified snapshot/status and samples.
    // Selection changes reject instead of relabelling an unrelated prepared product.
    bool updateMetadata(Publication& publication, Duration duration) const;

private:
    enum class Binding { ConfigureOnly, GraphicalMesh, CurrentLayerMesh };

    Rasterization::Rasterizer* rasterizerFor(int group) const;
    Rasterization::Rasterizer* bind(int group, Binding binding);
    Mesh* meshFor(int group) const;
    bool isActive(int group) const;
    bool guidesAvailable(const Mesh& mesh) const;
    bool available(Publication& publication) const;
    bool isCurrentEffective(const MeshLibrary::LayerTarget& target, const Mesh* expectedMesh) const;
    static void configureEnvelope(EnvRasterizer& envelope, MorphPosition& position);
    Publication metadata(int group, Duration duration) const;
    void capturePrepared(Publication& publication) const;

    SingletonRepo& repo;
};
