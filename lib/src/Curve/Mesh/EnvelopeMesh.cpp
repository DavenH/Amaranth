#include "EnvelopeMesh.h"
#include "Vertex.h"
#include <Obj/MorphPosition.h>
#include "VertCube.h"
#include <App/Doc/PresetJson.h>
#include <Definitions.h>

#include <algorithm>

EnvelopeMesh::EnvelopeMesh(const String& name) :
        Mesh(name) {
}

void EnvelopeMesh::spanFullTime(VertCube& cube) {
    VertCube::Face lowFace = cube.getFace(Vertex::Time, VertCube::LowPole);
    VertCube::Face highFace = cube.getFace(Vertex::Time, VertCube::HighPole);

    for (int index = 0; index < 4; ++index) {
        lowFace[index]->values[Vertex::Time] = 0.f;
        highFace[index]->values[Vertex::Time] = 1.f;
    }
}

float EnvelopeMesh::getPositionOfCubeAt(VertCube* line, MorphPosition pos) {
    if(line == nullptr) {
        return -1.f;
    }

    pos.time = 0;
    VertCube::ReductionData reduce;
    line->getFinalIntercept(reduce, pos);

    if(reduce.pointOverlaps) {
        return reduce.v[Vertex::Phase];
    }

    return -1.f;
}

void EnvelopeMesh::writeXML(XmlElement* envLayersElem) const {
    auto* envMeshElem = new XmlElement("EnvelopeMesh");
    auto* mainMeshElem = new XmlElement("MainMesh");
    auto* loopIndicesElem = new XmlElement("LoopIndices");
    auto* sustIndicesElem = new XmlElement("SustIndices");

    Mesh::writeXML(mainMeshElem);

    for (int i = 0; i < cubes.size(); ++i) {
        VertCube* line = cubes[i];

        if (line == nullptr) {
            continue;
        }

        if (loopCubes.find(line) != loopCubes.end()) {
            auto* loopIndexElem = new XmlElement("LoopIndex");
            loopIndexElem->setAttribute("index", i);
            loopIndicesElem->addChildElement(loopIndexElem);
        }

        if (sustainCubes.find(line) != sustainCubes.end()) {
            auto* sustIndexElem = new XmlElement("SustIndex");
            sustIndexElem->setAttribute("index", i);
            sustIndicesElem->addChildElement(sustIndexElem);
        }
    }

    envMeshElem->setAttribute("name", name);
    envMeshElem->addChildElement(mainMeshElem);
    envMeshElem->addChildElement(loopIndicesElem);
    envMeshElem->addChildElement(sustIndicesElem);
    envLayersElem->addChildElement(envMeshElem);
}

bool EnvelopeMesh::readXML(const XmlElement* envLayersElem) {
    XmlElement* envMeshElem = envLayersElem->getChildByName("EnvelopeMesh");
    if(envMeshElem == nullptr) {
        return false;
    }

    XmlElement* mainMeshElem = envMeshElem->getChildByName("MainMesh");

    if(mainMeshElem != nullptr) {
        Mesh::readXML(mainMeshElem);
    }

    XmlElement* sustIndicesElem = envMeshElem->getChildByName("SustIndices");
    XmlElement* loopIndicesElem = envMeshElem->getChildByName("LoopIndices");

    if (loopIndicesElem != nullptr) {
        loopCubes.clear();
        for(auto loopIndexElem : loopIndicesElem->getChildWithTagNameIterator("LoopIndex")) {
            int index = loopIndexElem->getIntAttribute("index", -1);

            if (isPositiveAndBelow(index, (int) cubes.size())) {
                loopCubes.insert(cubes[index]);
            }
        }
    } else {
        int loopIndex = envMeshElem->getIntAttribute("sustainIndex", -1);

        if (isPositiveAndBelow(loopIndex, (int) cubes.size())) {
            clampSharpness(cubes[loopIndex]);
            loopCubes.insert(cubes[loopIndex]);
        }
    }

    if (sustIndicesElem != nullptr) {
        sustainCubes.clear();
        for(auto sustIndexElem : sustIndicesElem->getChildWithTagNameIterator("SustIndex")) {
            int index = sustIndexElem->getIntAttribute("index", -1);

            if (isPositiveAndBelow(index, (int) cubes.size())) {
                sustainCubes.insert(cubes[index]);
            }
        }
    } else {
        int sustainIndex = envMeshElem->getIntAttribute("sustainIndex2", -1);

        if (isPositiveAndBelow(sustainIndex, (int) cubes.size())) {
            clampSharpness(cubes[sustainIndex]);
            sustainCubes.insert(cubes[sustainIndex]);
        }
    }

    if (sustainCubes.empty() && sustIndicesElem == nullptr && !cubes.empty()) {
        setSustainToRightmost();
    }

    return true;
}

var EnvelopeMesh::writeJSON() const {
    auto json = PresetJson::object();
    Array<var> loopIndices, sustainIndices;

    json->setProperty("name", name);
    json->setProperty("mainMesh", Mesh::writeJSON());

    for (int i = 0; i < cubes.size(); ++i) {
        VertCube* line = cubes[i];

        if (loopCubes.find(line) != loopCubes.end()) {
            loopIndices.add(i);
        }

        if (sustainCubes.find(line) != sustainCubes.end()) {
            sustainIndices.add(i);
        }
    }

    json->setProperty("loopIndices", var(loopIndices));
    json->setProperty("sustainIndices", var(sustainIndices));

    return PresetJson::toVar(json);
}

bool EnvelopeMesh::readJSON(const var& object) {
    const Array<var>* loopIndices = PresetJson::getArray(PresetJson::property(object, "loopIndices"));
    const Array<var>* sustainIndices = PresetJson::getArray(PresetJson::property(object, "sustainIndices"));

    if (!Mesh::readJSON(PresetJson::property(object, "mainMesh"))) {
        return false;
    }

    name = PresetJson::stringProperty(object, "name", name);
    loopCubes.clear();
    sustainCubes.clear();

    if (loopIndices != nullptr) {
        for (const auto& entry : *loopIndices) {
            int index = int(entry);

            if (isPositiveAndBelow(index, (int) cubes.size())) {
                loopCubes.insert(cubes[index]);
            }
        }
    }

    if (sustainIndices != nullptr) {
        for (const auto& entry : *sustainIndices) {
            int index = int(entry);

            if (isPositiveAndBelow(index, (int) cubes.size())) {
                sustainCubes.insert(cubes[index]);
            }
        }
    }

    if (sustainCubes.empty() && sustainIndices == nullptr && !cubes.empty()) {
        setSustainToRightmost();
    }

    return true;
}

bool EnvelopeMesh::equals(const EnvelopeMesh& other) const {
    if (!Mesh::equals(other)) {
        return false;
    }
    auto indices = [](const auto& cubesToFind, const auto& allCubes) {
        std::vector<size_t> result;
        for (const auto* cube : cubesToFind) {
            result.push_back((size_t) std::distance(
                    allCubes.begin(), std::find(allCubes.begin(), allCubes.end(), cube)));
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    return indices(loopCubes, cubes) == indices(other.loopCubes, other.cubes)
            && indices(sustainCubes, cubes) == indices(other.sustainCubes, other.cubes);
}

void EnvelopeMesh::setSustainToLast() {
    sustainCubes.insert(cubes.back());
}

void EnvelopeMesh::destroy() {
    sustainCubes.clear();
    loopCubes.clear();

    Mesh::destroy();
}

void EnvelopeMesh::clampSharpness(VertCube* line) {
    if (line->getCompGuideCurve() >= 0) {
        return;
    }

    for (int i = 0; i < VertCube::numVerts; ++i) {
        line->getVertex(i)->setMaxSharpness();
    }
}

void EnvelopeMesh::setSustainToRightmost() {
    sustainCubes.clear();

    set<float> blueSlicePoints, redSlicePoints;

    for(auto line : cubes) {
        for (int j = 0; j < 4; ++j) {
            blueSlicePoints.insert(line->lineVerts[j]->values[Vertex::Blue]);
            redSlicePoints.insert(line->lineVerts[j]->values[Vertex::Red]);
        }
    }

    VertCube::ReductionData reduce;

    for(float blueSlicePoint : blueSlicePoints) {
        float blueSlice = jmin(1.f, blueSlicePoint + 0.0001f);

        for(float redSlicePoint : redSlicePoints) {

            // increase by a fraction so that overlap test finds line in front
            float redSlice = jmin(1.f, redSlicePoint + 0.0001f);
            float maxX = -1;

            VertCube* maxLine = nullptr;

            for(auto& line : cubes) {
                if (line == nullptr) {
                    continue;
                }

                line->getFinalIntercept(reduce, MorphPosition(0, redSlice, blueSlice));

                if (reduce.pointOverlaps) {
                    float x = reduce.v.values[Vertex::Phase];

                    if(x > maxX) {
                        maxLine = line;
                        maxX = x;
                    }
                }
            }

            if (maxLine != nullptr) {
                clampSharpness(maxLine);
                sustainCubes.insert(maxLine);
            }
        }
    }
}
