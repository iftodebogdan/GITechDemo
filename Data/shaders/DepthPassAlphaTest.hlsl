#include "Utils.hlsli"

TEXTURE_2D_RESOURCE(DepthPassAlphaTest_Diffuse); // Diffuse color

CBUFFER_RESOURCE(DepthPassAlphaTest,
    GPU_float4x4 WorldViewProjMat;
);

#ifdef HLSL
struct VSOut
{
    float4 Position : SV_POSITION;
    float2 TexCoord : TEXCOORD0;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
struct VSIn
{
    float4 Position : POSITION;
    float2 TexCoord : TEXCOORD;
};

void vsmain(VSIn input, out VSOut output)
{
    output.Position = mul(DepthPassAlphaTestParams.WorldViewProjMat, input.Position);
    output.TexCoord = input.TexCoord;

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
float4 psmain(VSOut input) : SV_TARGET
{
    // Sample the diffuse texture
    float4 diffuseColor = SampleTexture(DepthPassAlphaTest_Diffuse, input.TexCoord);

    // Do an alpha-test
    ALPHA_TEST(diffuseColor.a, 0.5f);

    return float4(1.f, 0.f, 1.f, 1.f);
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
