#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/VertCube.h>
#include <Inter/MorphPositioner.h>

#include "CycleEnvelopeDefaults.h"

namespace CycleEnvelopeDefaults {
    namespace {
        struct DefaultPointAppender {
            bool operator()(float startTime, float phase, float amplitude, float curve) const {
                MorphPosition offset = source.getOffsetPosition(true);
                const MorphPosition box = MeshCubeConstruction::constrainInsertionBox(offset, minimumLength);
                // Retain the original per-point source-query cadence, even though
                // the full-Time envelope span makes startTime immaterial here.
                juce::ignoreUnused(startTime, source.usesLineDepthFor(Vertex::Phase));
                auto* cube = new VertCube(&mesh);
                MeshCubeConstruction::initialisePoint(*cube, box, phase, amplitude);
                MeshCubeConstruction::finishPoint(*cube, curve);
                EnvelopeMesh::spanFullTime(*cube);
                mesh.addCube(cube);
                return true;
            }

            EnvelopeMesh& mesh;
            MorphPositioner& source;
            float minimumLength;
        };
    }

    bool needsInitialisation(const EnvelopeMesh* mesh) {
        return mesh != nullptr && mesh->getNumCubes() == 0 && mesh->getNumVerts() == 0;
    }

    bool initialiseIfNeeded(EnvelopeMesh* mesh, Kind kind, const PointAppender& appendPoint) {
        if (!needsInitialisation(mesh)) {
            return false;
        }

        switch (kind) {
            case Kind::Volume:
                appendPoint(0.f, 0.f,    0.f,  1.f);
                appendPoint(0.f, 0.05f,  1.f,  0.5f);
                appendPoint(0.f, 0.7f,   0.8f, 0.3f);
                appendPoint(0.f, 0.999f, 0.8f, 1.f);
                mesh->setSustainToLast();
                appendPoint(0.f, 1.075f, 0.6f, -1.f);
                appendPoint(0.f, 1.15f,  0.f,  -1.f);
                appendPoint(0.f, 1.25f,  0.f,  -1.f);
                return true;

            case Kind::Pitch:
                appendPoint(0.f, 0.f,    0.5f, -1.f);
                appendPoint(0.f, 0.999f, 0.5f, -1.f);
                mesh->setSustainToLast();
                return true;

            case Kind::Scratch:
                appendPoint(0.f, 0.f,    0.f, 1.f);
                appendPoint(0.f, 0.999f, 1.f, 1.f);
                mesh->setSustainToLast();
                return true;
        }
        return false;
    }

    bool initialiseIfNeeded(EnvelopeMesh* mesh, Kind kind, MorphPositioner& source, float minimumLength) {
        if (!needsInitialisation(mesh)) {
            return false;
        }
        const DefaultPointAppender appender { *mesh, source, minimumLength };
        return initialiseIfNeeded(mesh, kind, std::cref(appender));
    }
}
