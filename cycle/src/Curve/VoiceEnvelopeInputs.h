#pragma once

#include <array>
#include <cstring>
#include <vector>

#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/VertCube.h>

// Cycle 1 editor meshes are mutable in place. A mesh pointer and morph alone
// cannot identify an envelope bake. Keep this key local to the voice that owns
// the waveform and only enable it for unguided, non-dynamic envelopes.
class VoiceEnvelopeInputs {
public:
    void prepare(const EnvelopeMesh* mesh) {
        valid = false;
        cells.resize(mesh == nullptr ? 0 : mesh->getCubes().size());
    }

    void invalidate() { valid = false; }

    bool update(const EnvelopeMesh& mesh, const MorphPosition& position) {
        const auto& cubes = mesh.getCubes();
        if (cubes.size() != cells.size() || cubes.empty()) {
            valid = false;
            return false;
        }

        const std::array<float, 6> coordinates {
            position.time, position.red, position.blue,
            position.time.getCurrentValue(), position.red.getCurrentValue(), position.blue.getCurrentValue()
        };
        bool unchanged = valid && morph == coordinates;
        valid = false;
        for (size_t i = 0; i < cubes.size(); ++i) {
            auto* cube = cubes[i];
            if (cube == nullptr || cube->isDeformed()) {
                return false;
            }
            if (!cells[i].update(mesh, *cube)) {
                unchanged = false;
            }
        }
        morph = coordinates;
        valid = true;
        return unchanged;
    }

private:
    struct Cell {
        bool update(const EnvelopeMesh& mesh, VertCube& cube) {
            const bool loop = mesh.loopCubes.count(&cube) != 0;
            const bool sustain = mesh.sustainCubes.count(&cube) != 0;
            bool same = source == &cube && loop == isLoop && sustain == isSustain;
            source = &cube;
            isLoop = loop;
            isSustain = sustain;
            for (size_t i = 0; i < VertCube::numVerts; ++i) {
                const auto* vertex = cube.lineVerts[i];
                if (vertex == nullptr) {
                    return false;
                }
                if (std::memcmp(values[i], vertex->values, sizeof(values[i])) != 0) {
                    std::memcpy(values[i], vertex->values, sizeof(values[i]));
                    same = false;
                }
            }
            return same;
        }

        const VertCube* source {};
        bool isLoop {};
        bool isSustain {};
        float values[VertCube::numVerts][Vertex::numElements] {};
    };

    bool valid {};
    std::array<float, 6> morph {};
    std::vector<Cell> cells;
};
