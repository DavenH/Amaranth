#pragma once

#include <utility>
#include <vector>

#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>

namespace EnvelopeConstructionProof {
    juce::String floatBits(float value);
    juce::var floatBits(const float* values, int size);
    juce::var operationCounts(const MeshOperationDiagnostics::Counts& counts);

    class Identities {
    public:
        void remember(const juce::String& name, const Mesh* mesh);
        void refresh(MeshLibrary& library);
        void refresh();
        juce::var mesh(const Mesh* value) const;
        juce::var vertex(const Vertex* value) const;
        juce::var cube(const VertCube* value) const;

    private:
        std::vector<std::pair<const Mesh*, juce::String>> meshes;
        std::vector<std::pair<const Vertex*, juce::String>> vertices;
        std::vector<std::pair<const VertCube*, juce::String>> cubes;
    };

    juce::var meshState(const Mesh* mesh, const Identities& identities);
    juce::var snapshotState(
            const Rasterization::SnapshotView& snapshot,
            const Identities& identities);
    juce::var rasterizerState(EnvRasterizer& rasterizer, const Identities& identities);

    struct MeshDestroyer {
        void operator()(Mesh* mesh) const;
    };
}
