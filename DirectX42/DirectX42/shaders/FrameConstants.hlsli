cbuffer FrameConstants : register(b0)
{
    row_major float4x4 world; // 64 байта: offset 0
    row_major float4x4 viewProjection; // 64 байта: offset 64

    float3 cameraPosition; // offset 128
    float pad0;

    float3 lightDirection; // offset 144: куда летят лучи
    float pad1;

    float4 lightColor; // offset 160
    float4 ambientColor; // offset 176
    float4 albedo; // offset 192

    float4 material; // offset 208: x=ka, y=kd, z=ks, w=shininess

    float4 pad2; // offset 224
    float4 pad3; // offset 240 -> итого 256 байт
};