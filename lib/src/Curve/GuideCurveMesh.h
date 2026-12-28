#pragma once

class Mesh;

class GuideCurveMesh {
public:
    static constexpr double padding = 0.05;

    static void initialiseIfNeeded(Mesh* mesh);
    static bool migrateLegacyPaddingIfNeeded(Mesh* mesh);
};
