#include <limits>

#include <App/AppConstants.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "CycleEffectMeshDefaults.h"

namespace {
    constexpr float irPadding = 0.0625f;
    constexpr float waveshaperPadding = 0.125f;

    struct VertexRange {
        float min {};
        float max {};
    };

    VertexRange getVertexRange(Mesh* mesh, int dim) {
        VertexRange range { std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest() };
        for (auto* vert : mesh->getVerts()) {
            const float value = vert->values[dim];
            range.min = jmin(range.min, value);
            range.max = jmax(range.max, value);
        }
        return range;
    }

    void remapVertexRange(Mesh* mesh, int dim, float minValue, float maxValue) {
        const float scale = maxValue - minValue;
        for (auto* vert : mesh->getVerts()) {
            vert->values[dim] = minValue + vert->values[dim] * scale;
        }
    }

    bool rangeAlreadyUsesEffectPadding(const VertexRange& range, float padding, bool hasRightPadding) {
        const float leftTolerance = padding * 0.375f;
        const float expectedMin = padding * 0.5f;
        if (range.min < expectedMin - leftTolerance) {
            return false;
        }
        if (!hasRightPadding) {
            return true;
        }
        const float expectedMax = 1.f - padding * 0.5f;
        return range.max <= expectedMax + leftTolerance;
    }
}

void CycleEffectMeshDefaults::initialiseIrModellerIfNeeded(Mesh* mesh) {
    if (mesh == nullptr || mesh->getNumVerts() > 0) {
        return;
    }

    const float padding = irPadding;
    auto& verts = mesh->getVerts();
    verts.push_back(new Vertex(padding * 0.5f, 0.5f));
    verts.push_back(new Vertex(padding - 0.001f, 0.5f));
    verts.push_back(new Vertex(padding + 0.001f, 0.5f));
    verts.push_back(new Vertex(padding + 0.003f, 0.5f));
    verts.push_back(new Vertex(padding + 0.005f, 1.0f));
    verts.push_back(new Vertex(padding + 0.010f, 0.1313f));
    verts.push_back(new Vertex(padding + 0.1f, 0.6f));
    verts.push_back(new Vertex(padding + 0.15f, 0.5f));
    verts.push_back(new Vertex(padding + 0.2f, 0.5f));
    verts.push_back(new Vertex(1.f, 0.5f));
}

void CycleEffectMeshDefaults::initialiseWaveshaperIfNeeded(Mesh* mesh) {
    if (mesh == nullptr || mesh->getNumVerts() > 0) {
        return;
    }

    const float padding = waveshaperPadding;
    auto& verts = mesh->getVerts();
    verts.push_back(new Vertex(padding * 0.5f, padding * 0.5f));
    verts.push_back(new Vertex(padding, padding));
    verts.push_back(new Vertex(1.f - padding, 1.f - padding));
    verts.push_back(new Vertex(1.f - padding * 0.5f, 1.f - padding * 0.5f));

    for (auto* vert : verts) {
        vert->setMaxSharpness();
    }
}

void CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded(Mesh* mesh) {
    if (mesh == nullptr || mesh->getNumVerts() == 0) {
        return;
    }
    const auto xRange = getVertexRange(mesh, Vertex::Phase);
    const auto yRange = getVertexRange(mesh, Vertex::Amp);
    if (rangeAlreadyUsesEffectPadding(xRange, waveshaperPadding, true)
            && rangeAlreadyUsesEffectPadding(yRange, waveshaperPadding, true)) {
        return;
    }
    remapVertexRange(mesh, Vertex::Phase, waveshaperPadding, 1.f - waveshaperPadding);
    remapVertexRange(mesh, Vertex::Amp, waveshaperPadding, 1.f - waveshaperPadding);
    mesh->setVersion(Constants::MeshFormatVersion);
    mesh->validate();
}

void CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded(Mesh* mesh) {
    if (mesh == nullptr || mesh->getNumVerts() == 0) {
        return;
    }
    const auto xRange = getVertexRange(mesh, Vertex::Phase);
    if (rangeAlreadyUsesEffectPadding(xRange, irPadding, false)) {
        return;
    }
    remapVertexRange(mesh, Vertex::Phase, irPadding, 1.f);
    mesh->setVersion(Constants::MeshFormatVersion);
    mesh->validate();
}
