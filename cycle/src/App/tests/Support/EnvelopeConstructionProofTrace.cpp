#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/VertCube.h>

#include "EnvelopeConstructionObservations.h"

namespace EnvelopeConstructionProof {
    namespace {
        template<typename T>
        juce::var reference(
                const T* value,
                const std::vector<std::pair<const T*, juce::String>>& entries) {
            if (value == nullptr) {
                return {};
            }
            const auto found = std::find_if(entries.begin(), entries.end(), [value](const auto& entry) {
                return entry.first == value;
            });
            REQUIRE(found != entries.end());
            return found->second;
        }

        template<typename T>
        void rememberReference(
                const T* value,
                const juce::String& name,
                std::vector<std::pair<const T*, juce::String>>& entries) {
            if (value == nullptr) {
                return;
            }
            const auto found = std::find_if(entries.begin(), entries.end(), [value](const auto& entry) {
                return entry.first == value;
            });
            if (found == entries.end()) {
                entries.emplace_back(value, name);
            }
        }

        juce::var markers(const std::set<VertCube*>& values, const Identities& identities) {
            std::vector<juce::String> names;
            for (const auto* cube : values) {
                names.push_back(identities.cube(cube).toString());
            }
            std::sort(names.begin(), names.end());
            juce::Array<juce::var> result;
            for (const auto& name : names) {
                result.add(name);
            }
            return result;
        }

        juce::var interceptState(const Intercept& intercept, const Identities& identities) {
            auto result = PresetJson::object();
            result->setProperty("cube", identities.cube(intercept.cube));
            result->setProperty("xyShapeAdjustedBits", juce::Array<juce::var> {
                    floatBits(intercept.x), floatBits(intercept.y),
                    floatBits(intercept.shp), floatBits(intercept.adjustedX) });
            result->setProperty("flags", juce::Array<juce::var> {
                    intercept.padBefore, intercept.padAfter, intercept.isWrapped });
            return PresetJson::toVar(result);
        }

        juce::var curveState(const Curve& curve, const Identities& identities) {
            auto result = PresetJson::object();
            result->setProperty("a", interceptState(curve.a, identities));
            result->setProperty("b", interceptState(curve.b, identities));
            result->setProperty("c", interceptState(curve.c, identities));
            result->setProperty("resolution", curve.curveRes);
            result->setProperty("resolutionIndex", curve.resIndex);
            result->setProperty("waveIndex", curve.waveIdx);
            // Unused transform tails and padded TransformParameters are not initialized.
            if (curve.curveRes > 0) {
                REQUIRE(curve.resIndex >= 0);
                REQUIRE(curve.resIndex < Curve::resolutions);
                const int initialized = Curve::resolution >> curve.resIndex;
                result->setProperty("transformXBits", floatBits(curve.transformX, initialized));
                result->setProperty("transformYBits", floatBits(curve.transformY, initialized));
            }
            return PresetJson::toVar(result);
        }

        juce::var vertexState(const Vertex& vertex, const Identities& identities) {
            auto result = PresetJson::object();
            juce::Array<juce::var> owners;
            for (const auto* owner : vertex.owners) {
                owners.add(identities.cube(owner));
            }
            result->setProperty("id", identities.vertex(&vertex));
            result->setProperty("valueBits", floatBits(vertex.values, Vertex::numElements));
            result->setProperty("owners", owners);
            return PresetJson::toVar(result);
        }

        juce::var cubeState(const VertCube& cube, const Identities& identities) {
            auto result = PresetJson::object();
            juce::Array<juce::var> corners;
            juce::Array<juce::var> channels;
            for (int index = 0; index < static_cast<int>(VertCube::numVerts); ++index) {
                corners.add(identities.vertex(cube.getVertex(index)));
            }
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                channels.add(static_cast<int>(cube.guideCurveAt(dimension)));
            }
            result->setProperty("id", identities.cube(&cube));
            result->setProperty("corners", corners);
            result->setProperty("guideChannels", channels);
            result->setProperty("guideGainBits", floatBits(cube.guideCurveGains, Vertex::numElements));
            return PresetJson::toVar(result);
        }

        juce::var morphState(const MorphPosition& position) {
            auto result = PresetJson::object();
            result->setProperty("currentBits", juce::Array<juce::var> {
                    floatBits(position.time.getCurrentValue()), floatBits(position.red.getCurrentValue()),
                    floatBits(position.blue.getCurrentValue()) });
            result->setProperty("targetBits", juce::Array<juce::var> {
                    floatBits(position.time.getTargetValue()), floatBits(position.red.getTargetValue()),
                    floatBits(position.blue.getTargetValue()) });
            result->setProperty("depthBits", juce::Array<juce::var> {
                    floatBits(position.timeDepth), floatBits(position.redDepth), floatBits(position.blueDepth) });
            return PresetJson::toVar(result);
        }
    }

    juce::String floatBits(float value) {
        static_assert(sizeof(float) == sizeof(std::uint32_t));
        static_assert(std::numeric_limits<float>::is_iec559);
        std::uint32_t bits {};
        std::memcpy(&bits, &value, sizeof(bits));
        return juce::String::toHexString(static_cast<juce::int64>(bits)).paddedLeft('0', 8);
    }

    juce::var floatBits(const float* values, int size) {
        juce::Array<juce::var> result;
        for (int index = 0; index < size; ++index) {
            result.add(floatBits(values[index]));
        }
        return result;
    }

    juce::var operationCounts(const MeshOperationDiagnostics::Counts& counts) {
        auto result = PresetJson::object();
        result->setProperty("deepMeshCopies", static_cast<juce::int64>(counts.deepMeshCopies));
        result->setProperty("vertexCopies", static_cast<juce::int64>(counts.vertexCopies));
        result->setProperty("ownerEntriesCopied", static_cast<juce::int64>(counts.ownerEntriesCopied));
        result->setProperty("jsonWrites", static_cast<juce::int64>(counts.jsonWrites));
        result->setProperty("xmlWrites", static_cast<juce::int64>(counts.xmlWrites));
        result->setProperty("jsonReads", static_cast<juce::int64>(Mesh::getJsonReadCount()));
        return PresetJson::toVar(result);
    }

    void Identities::remember(const juce::String& name, const Mesh* value) {
        rememberReference(value, name, meshes);
        refresh();
    }

    void Identities::refresh(MeshLibrary& library) {
        for (int group = 0; group < library.getNumGroups(); ++group) {
            const auto& layers = library.getLayerGroup(group).layers;
            for (size_t index = 0; index < layers.size(); ++index) {
                rememberReference(layers[index].mesh,
                        "group/" + juce::String(group) + "/layer/" + juce::String(static_cast<int>(index)), meshes);
            }
        }
        refresh();
    }

    void Identities::refresh() {
        for (const auto& entry : meshes) {
            for (size_t index = 0; index < entry.first->getVerts().size(); ++index) {
                rememberReference(entry.first->getVerts()[index],
                        entry.second + "/vertex/" + juce::String(static_cast<int>(index)), vertices);
            }
            for (size_t index = 0; index < entry.first->getCubes().size(); ++index) {
                rememberReference(entry.first->getCubes()[index],
                        entry.second + "/cube/" + juce::String(static_cast<int>(index)), cubes);
            }
        }
    }

    juce::var Identities::mesh(const Mesh* value) const { return reference(value, meshes); }
    juce::var Identities::vertex(const Vertex* value) const { return reference(value, vertices); }
    juce::var Identities::cube(const VertCube* value) const { return reference(value, cubes); }

    juce::var meshState(const Mesh* mesh, const Identities& identities) {
        if (mesh == nullptr) {
            return {};
        }
        auto result = PresetJson::object();
        juce::Array<juce::var> vertices;
        juce::Array<juce::var> cubes;
        for (const auto* vertex : mesh->getVerts()) {
            REQUIRE(vertex != nullptr);
            vertices.add(vertexState(*vertex, identities));
        }
        for (const auto* cube : mesh->getCubes()) {
            REQUIRE(cube != nullptr);
            cubes.add(cubeState(*cube, identities));
        }
        result->setProperty("id", identities.mesh(mesh));
        result->setProperty("name", mesh->getName());
        result->setProperty("version", mesh->getVersion());
        result->setProperty("vertices", vertices);
        result->setProperty("cubes", cubes);
        const auto* envelope = dynamic_cast<const EnvelopeMesh*>(mesh);
        result->setProperty("envelope", envelope != nullptr);
        if (envelope != nullptr) {
            result->setProperty("loop", markers(envelope->loopCubes, identities));
            result->setProperty("sustain", markers(envelope->sustainCubes, identities));
        }
        return PresetJson::toVar(result);
    }

    juce::var snapshotState(const Rasterization::SnapshotView& snapshot, const Identities& identities) {
        auto result = PresetJson::object();
        juce::Array<juce::var> intercepts;
        juce::Array<juce::var> curves;
        juce::Array<juce::var> depth;
        for (const auto& intercept : snapshot.intercepts()) {
            intercepts.add(interceptState(intercept, identities));
        }
        for (const auto& curve : snapshot.curves()) {
            curves.add(curveState(curve, identities));
        }
        for (const auto& point : snapshot.colorPoints()) {
            depth.add(juce::Array<juce::var> { identities.cube(point.cube), point.num,
                    floatBits(point.before.x), floatBits(point.before.y), floatBits(point.mid.x),
                    floatBits(point.mid.y), floatBits(point.after.x), floatBits(point.after.y) });
        }
        result->setProperty("intercepts", intercepts);
        result->setProperty("curves", curves);
        result->setProperty("depth", depth);
        result->setProperty("sampleable", snapshot.isSampleable());
        result->setProperty("wraps", snapshot.wrapsVertices());
        result->setProperty("padding", snapshot.paddingSize());
        result->setProperty("zeroIndex", snapshot.zeroIndex());
        result->setProperty("oneIndex", snapshot.oneIndex());
        const auto x = snapshot.waveX();
        const auto y = snapshot.waveY();
        result->setProperty("waveXBits", floatBits(x.get(), x.size()));
        result->setProperty("waveYBits", floatBits(y.get(), y.size()));
        return PresetJson::toVar(result);
    }

    juce::var rasterizerState(EnvRasterizer& rasterizer, const Identities& identities) {
        auto result = PresetJson::object();
        int loop;
        int sustain;
        rasterizer.getIndices(loop, sustain);
        result->setProperty("mesh", identities.mesh(rasterizer.getEnvMesh()));
        result->setProperty("mode", rasterizer.getMode());
        result->setProperty("scaling", static_cast<int>(rasterizer.getScalingType()));
        result->setProperty("oneSamplePerCycle", rasterizer.wantsOneSamplePerCycle());
        result->setProperty("morph", morphState(rasterizer.getMorphPosition()));
        result->setProperty("indices", juce::Array<juce::var> { loop, sustain });
        result->setProperty("hasRelease", rasterizer.hasReleaseCurve());
        result->setProperty("snapshot", snapshotState(rasterizer.snapshotView(), identities));
        return PresetJson::toVar(result);
    }

    void MeshDestroyer::operator()(Mesh* mesh) const {
        if (mesh != nullptr) {
            mesh->destroy();
            delete mesh;
        }
    }


}
