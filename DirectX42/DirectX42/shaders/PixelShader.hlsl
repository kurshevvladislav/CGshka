#include "FrameConstants.hlsli"

struct PSInput
{
    float4 position : SV_POSITION;
    float3 worldPosition : TEXCOORD0;
    float3 worldNormal : TEXCOORD1;
};

float4 PSMain(PSInput input) : SV_TARGET
{
    const float3 N = normalize(input.worldNormal);
    const float3 L = normalize(-lightDirection); // из точки к свету
    const float3 V = normalize(cameraPosition - input.worldPosition); // из точки к камере

    const float ka = material.x;
    const float kd = material.y;
    const float ks = material.z;
    const float shininess = material.w;

    // Ambient
    const float3 ambient = albedo.rgb * ambientColor.rgb * ka;

    float3 diffuse = float3(0.0f, 0.0f, 0.0f);
    float3 specular = float3(0.0f, 0.0f, 0.0f);

    const float NdotL = dot(N, L);
    if (NdotL > 0.0f)
    {
        // Diffuse
        diffuse = albedo.rgb * lightColor.rgb * (kd * NdotL);

        // Specular
        const float3 R = normalize(2.0f * NdotL * N - L);
        const float RdotV = dot(R, V);
        if (RdotV > 0.0f)
        {
            specular = lightColor.rgb * (ks * pow(RdotV, shininess));
        }
    }

    const float3 color = ambient + diffuse + specular;
    return float4(color, 1.0f);
}