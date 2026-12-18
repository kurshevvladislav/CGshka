#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "math/vec.h"

namespace engine {

    struct MeshVertex {
        Vec3 position;
        Vec3 normal;
    };

    struct Mesh {
        std::vector<MeshVertex> vertices;
        std::vector<std::uint32_t> indices;

        std::size_t triangleCount() const { return indices.size() / 3; }
    };

    bool loadObj(const std::string& path, Mesh& outMesh);

    void printMeshInfo(const Mesh& mesh);

    bool meshHasNormals(const Mesh& mesh);

    void computeVertexNormals(Mesh& mesh);

} // namespace engine