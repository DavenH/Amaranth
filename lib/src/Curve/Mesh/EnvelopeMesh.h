#pragma once

#include <set>
#include "Mesh.h"
#include <Obj/MorphPosition.h>

using std::set;

class EnvelopeMesh :
        public Mesh {
public:
    explicit EnvelopeMesh(const String& name);
    float getPositionOfCubeAt(VertCube* line, MorphPosition pos);
    void setSustainToRightmost();
    void setSustainToLast();
    static void spanFullTime(VertCube& cube);
    void destroy() override;

    void writeXML(XmlElement* element) const override;
    bool readXML(const XmlElement* element) override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;
    [[nodiscard]] bool equals(const EnvelopeMesh& other) const;

    set<VertCube*> loopCubes;
    set<VertCube*> sustainCubes;

private:
    void clampSharpness(VertCube* line);
};
