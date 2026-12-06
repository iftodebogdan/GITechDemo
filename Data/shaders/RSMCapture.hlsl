#include "Utils.hlsli"

TEXTURE_2D_RESOURCE(RSMCapture_Diffuse); // Diffuse color

CBUFFER_RESOURCE(RSMCapture,
    GPU_float4x4 RSMWorldViewProjMat;
);

#ifdef HLSL
struct VSOut
{
    float4 Position :   SV_POSITION;
    float2 TexCoord :   TEXCOORD0;
    float3 Normal   :   NORMAL;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
struct VSIn
{
    float4 Position :   POSITION;
    float2 TexCoord :   TEXCOORD;
    float3 Normal   :   NORMAL;
};

void vsmain(VSIn input, out VSOut output)
{
    output.Position = mul(RSMCaptureParams.RSMWorldViewProjMat, input.Position);
    output.TexCoord = input.TexCoord;
    output.Normal = normalize(mul((float3x3)FrameParams.LightWorldViewMat, input.Normal));

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
struct PSOut
{
    float4 Flux     :   SV_TARGET0;
    float4 Normal   :   SV_TARGET1;
};

void psmain(VSOut input, out PSOut output)
{
    // Sample the diffuse texture
    const float4 diffuseColor = SampleTexture(RSMCapture_Diffuse, input.TexCoord);
    output.Flux = diffuseColor;

    // Vertex normal will suffice
    output.Normal = EncodeNormal(input.Normal);
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
