#pragma once

#include <optional>
#include <string>
#include <vector>

#include <App/SourceLayerMembership.h>
#include <App/TimeGraphicSource.h>

#include "AmplitudeEdits.h"
#include "AuthoringSelection.h"

class CycleMorphDocument;
class SingletonRepo;

namespace CycleQt {

struct AuthoredVertex {
    float time {};
    float red {};
    float blue {};
    float phase {};
    float amplitude {};
};

// Native authored Time inspection state. Storage owns slot identity and selected
// vertices; this projection owns remembered indices/names and checked edit targets.
// Session history, command delivery and dirty/publication policy remain outside.
class TimeAuthoringState final {
public:
    explicit TimeAuthoringState(SingletonRepo& repo);

    int selectedLayer() const;
    int selectedVertex() const;
    int vertexCount() const;
    int cubeCount() const;
    const std::vector<std::string>& layerNames() const { return names; }
    AuthoredVertex selectedVertexValues() const;
    std::optional<CubeSelectionSnapshot> selectedCube() const;

    bool canSelectVertex(int index) const;
    void selectVertex(int index);
    bool clearSelection();
    void rememberReplayedVertex(int layer, int index);
    void rememberVertex(const MeshLibrary::LayerTarget& target, int index);
    bool canEditAmplitude() const;
    AmplitudeEdits::Target amplitudeTarget() const;

    void reconcileDocument();
    void refreshEligibility();
    bool observeBinding();
    void membershipAccepted(SourceLayerMembership::Kind kind, int layer);
    void membershipChanged(const SourceLayerMembership::Result& result);
    void replacementAccepted(const MeshLibrary::LayerTarget& target, const Mesh& incoming);

private:
    Mesh* mesh() const;
    Vertex* vertex() const;

    MeshLibrary& library;
    CycleMorphDocument& morph;
    TimeGraphicSource graphics;
    Mesh* observedMesh {};
    std::vector<int> vertices;
    std::vector<std::string> names;
    TimeGraphicSource::Status status { TimeGraphicSource::Status::Empty };
};

}
