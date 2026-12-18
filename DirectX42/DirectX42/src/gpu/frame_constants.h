#pragma once

#include "framework/framework.h"

#include <cstddef>

namespace engine {

    using DirectX::XMFLOAT3;
    using DirectX::XMFLOAT4;
    using DirectX::XMFLOAT4X4;

    struct alignas(16) FrameConstants {
        XMFLOAT4X4 world;                   // offset 0:  64 байта
        XMFLOAT4X4 viewProjection;          // offset 64: 64 байта

        XMFLOAT3 cameraPosition;            // offset 128
        float pad0 = 0.0f;

        XMFLOAT3 lightDirection;            // offset 144: куда летят лучи
        float pad1 = 0.0f;

        XMFLOAT4 lightColor;                // offset 160
        XMFLOAT4 ambientColor;              // offset 176
        XMFLOAT4 albedo;                    // offset 192
        XMFLOAT4 material;                  // offset 208: x=ka, y=kd, z=ks, w=shininess
        XMFLOAT4 pad2;                      // offset 224
        XMFLOAT4 pad3;                      // offset 240
    };

    static_assert(offsetof(FrameConstants, world) == 0);
    static_assert(offsetof(FrameConstants, viewProjection) == 64);
    static_assert(offsetof(FrameConstants, cameraPosition) == 128);
    static_assert(offsetof(FrameConstants, lightDirection) == 144);
    static_assert(offsetof(FrameConstants, lightColor) == 160);
    static_assert(offsetof(FrameConstants, ambientColor) == 176);
    static_assert(offsetof(FrameConstants, albedo) == 192);
    static_assert(offsetof(FrameConstants, material) == 208);
    static_assert(sizeof(FrameConstants) == 256);

} // namespace engine