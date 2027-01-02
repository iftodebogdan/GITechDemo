#include "Utils.hlsli"

TEXTURE_2D_RESOURCE(GBufferGeneration_Diffuse);     // Diffuse color
TEXTURE_2D_RESOURCE(GBufferGeneration_Normal);      // Normal map
TEXTURE_2D_RESOURCE(GBufferGeneration_Spec);        // Specular map
TEXTURE_2D_RESOURCE(GBufferGeneration_MatType);     // Material type
TEXTURE_2D_RESOURCE(GBufferGeneration_Roughness);   // Roughness

CBUFFER_RESOURCE(GBufferGeneration,
    GPU_float4x4 WorldViewProjMat;
    GPU_float4x4 WorldViewMat;
    GPU_float SpecIntensity; // In case there is no specular map available
    GPU_bool HasNormalMap;   // Is normal map available?
    GPU_bool HasSpecMap;     // Is specular map available?
    GPU_float Metalness;     // Multiplied with the texture, if there is one
    GPU_float Roughness;     // Multiplied with the texture, if there is one
    GPU_bool HasMetalnessMap;
    GPU_bool HasRoughnessMap;
);

#ifdef HLSL
struct VSOut
{
    float4 Position : SV_POSITION;
    float2 TexCoord : TEXCOORD0;
    float3 Normal   : NORMAL;
    float3 Tangent  : TANGENT;
    float3 Binormal : BINORMAL;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
struct VSIn
{
    float4 Position : POSITION;
    float2 TexCoord : TEXCOORD;
    float3 Normal   : NORMAL;
    float3 Tangent  : TANGENT;
    float3 Binormal : BINORMAL;
};

void vsmain(VSIn input, out VSOut output)
{
    output.Position = mul(GBufferGenerationParams.WorldViewProjMat, input.Position);
    output.TexCoord = input.TexCoord;
    output.Normal   = normalize(mul((float3x3)GBufferGenerationParams.WorldViewMat, input.Normal));
    output.Tangent  = normalize(mul((float3x3)GBufferGenerationParams.WorldViewMat, input.Tangent));
    output.Binormal = normalize(mul((float3x3)GBufferGenerationParams.WorldViewMat, input.Binormal));
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
struct PSOut
{
    float4 Diffuse      : SV_TARGET0;
    float4 Normal       : SV_TARGET1;
    float4 Material     : SV_TARGET2;
    float4 VertexNormal : SV_TARGET3;
};

void psmain(VSOut input, out PSOut output)
{
    // Sample the diffuse texture
    float4 diffuseColor = SampleTexture(GBufferGeneration_Diffuse, input.TexCoord);

    // Early alpha-test
    ALPHA_TEST(diffuseColor.a, 0.5f);

    // Sample the specular texture, if present
    if(GBufferGenerationParams.HasSpecMap)
        diffuseColor.a = SampleTexture(GBufferGeneration_Spec, input.TexCoord).r;
    else
        diffuseColor.a = GBufferGenerationParams.SpecIntensity;

    // Sample the normal map, if present
    float3 normalMap = float3(0.f, 0.f, 0.f);
    if(GBufferGenerationParams.HasNormalMap)
        normalMap = SampleTexture(GBufferGeneration_Normal, input.TexCoord).rgb * 2.f - 1.f;
    const float3 normal = input.Normal + normalMap.x * input.Tangent + normalMap.y * input.Binormal;

    // Sample the material type (metallic/dielectric) texture, if present
    float matType = GBufferGenerationParams.Metalness;
    if(GBufferGenerationParams.HasMetalnessMap)
        matType *= SampleTexture(GBufferGeneration_MatType, input.TexCoord).r;

    // Sample the roughness texture, if present
    float roughness = GBufferGenerationParams.Roughness;
    if(GBufferGenerationParams.HasRoughnessMap)
        roughness *= SampleTexture(GBufferGeneration_Roughness, input.TexCoord).r;

    // Final values
    output.Diffuse = diffuseColor;
    output.Normal = EncodeNormal(normal);
    output.Material = float4(matType, roughness, 0.f, 0.f);
    output.VertexNormal = EncodeNormal(input.Normal); // low frequency vertex normals required to reduce noise from indirect lighting
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
