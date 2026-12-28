#include "GuideCurveMesh.h"

#include <App/AppConstants.h>
#include <Array/ScopedAlloc.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

void GuideCurveMesh::initialiseIfNeeded(Mesh* mesh) {
    if (mesh == nullptr || mesh->getNumVerts() > 0) {
        return;
    }

    const float inset = padding;
    auto& vertices = mesh->getVerts();
    vertices.push_back(new Vertex(inset, 0.5f));
    vertices.push_back(new Vertex(1.f - inset, 0.5f));
    vertices[0]->setMaxSharpness();
    vertices[1]->setMaxSharpness();
}

bool GuideCurveMesh::migrateLegacyPaddingIfNeeded(Mesh* mesh) {
    if (mesh == nullptr || mesh->getNumVerts() == 0) {
        return false;
    }

    ScopedAlloc<float> phases(mesh->getNumVerts());
    const auto& vertices = mesh->getVerts();
    for (int index = 0; index < phases.size(); ++index) {
        phases[index] = vertices[index]->values[Vertex::Phase];
    }

    const float inset = padding;
    float minimum;
    float maximum;
    phases.minmax(minimum, maximum);
    if (minimum >= inset * 0.75f && maximum <= 1.f - inset * 0.75f) {
        return false;
    }

    phases.mul((1.f - inset) - inset).add(inset);
    for (int index = 0; index < phases.size(); ++index) {
        vertices[index]->values[Vertex::Phase] = phases[index];
    }
    mesh->setVersion(Constants::MeshFormatVersion);
    mesh->validate();
    return true;
}
