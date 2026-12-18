#pragma once

#include "framework/framework.h"

#include <cstdint>
#include <vector>

namespace engine {

    using DirectX::XMFLOAT3;

    struct Vertex {
        XMFLOAT3 position;
        XMFLOAT3 normal;
    };

    struct MeshData {
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
    };

    MeshData createCubeMesh();

    const D3D12_INPUT_ELEMENT_DESC* vertexInputElements();
    UINT vertexInputElementCount();

} // namespace engine