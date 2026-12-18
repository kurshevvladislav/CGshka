#include "gpu/mesh.h"

#include <cstddef>

namespace engine {

    namespace {

        void addFace(MeshData& mesh, XMFLOAT3 normal,
            XMFLOAT3 p0, XMFLOAT3 p1, XMFLOAT3 p2, XMFLOAT3 p3) {
            const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());

            mesh.vertices.push_back({ p0, normal });
            mesh.vertices.push_back({ p1, normal });
            mesh.vertices.push_back({ p2, normal });
            mesh.vertices.push_back({ p3, normal });

            mesh.indices.push_back(base + 0);
            mesh.indices.push_back(base + 1);
            mesh.indices.push_back(base + 2);
            mesh.indices.push_back(base + 0);
            mesh.indices.push_back(base + 2);
            mesh.indices.push_back(base + 3);
        }

    } // namespace

    MeshData createCubeMesh() {
        const float h = 0.5f;

        MeshData mesh;
        mesh.vertices.reserve(24);
        mesh.indices.reserve(36);

        addFace(mesh, { 0.0f, 0.0f, 1.0f },
            { -h, -h, h }, { h, -h, h }, { h, h, h }, { -h, h, h });      // +Z
        addFace(mesh, { 0.0f, 0.0f, -1.0f },
            { h, -h, -h }, { -h, -h, -h }, { -h, h, -h }, { h, h, -h }); // -Z
        addFace(mesh, { 1.0f, 0.0f, 0.0f },
            { h, -h, h }, { h, -h, -h }, { h, h, -h }, { h, h, h });      // +X
        addFace(mesh, { -1.0f, 0.0f, 0.0f },
            { -h, -h, -h }, { -h, -h, h }, { -h, h, h }, { -h, h, -h }); // -X
        addFace(mesh, { 0.0f, 1.0f, 0.0f },
            { -h, h, h }, { h, h, h }, { h, h, -h }, { -h, h, -h });     // +Y
        addFace(mesh, { 0.0f, -1.0f, 0.0f },
            { -h, -h, -h }, { h, -h, -h }, { h, -h, h }, { -h, -h, h }); // -Y

        return mesh;
    }

    const D3D12_INPUT_ELEMENT_DESC* vertexInputElements() {
        static const D3D12_INPUT_ELEMENT_DESC elements[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex, position)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex, normal)),   D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };
        return elements;
    }

    UINT vertexInputElementCount() {
        return 2;
    }

} // namespace engine