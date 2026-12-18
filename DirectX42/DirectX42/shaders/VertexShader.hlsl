#include "FrameConstants.hlsli"

struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
};

struct VSOutput
{
    float4 position : SV_POSITION;     // clip-space позиция
    float3 worldPosition : TEXCOORD0;  // мировая позиция
    float3 worldNormal : TEXCOORD1;    // мировая нормаль
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;

    const float4 worldPosition = mul(float4(input.position, 1.0f), world);
    output.worldPosition = worldPosition.xyz;
    output.position = mul(worldPosition, viewProjection);

    // Нормаль — направление (w = 0): перенос на неё не влияет.
    output.worldNormal = mul(float4(input.normal, 0.0f), world).xyz;

    return output;
}