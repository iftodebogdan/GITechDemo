#include "Utils.hlsli"
#include "PostProcessingUtils.hlsli"

TEXTURE_2D_RESOURCE(DepthCopy_Source);  // Source depth texture

//CBUFFER_RESOURCE(DepthCopy,
//
//);

#ifdef HLSL
struct VSOut
{
    float4  Position : SV_POSITION;
    float2  TexCoord : TEXCOORD0;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
void vsmain(float4 position : POSITION, out VSOut output)
{
    output.Position = position;
    output.TexCoord = position.xy * float2(0.5f, -0.5f) + float2(0.5f, 0.5f);

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
struct PSOut
{
    float4  DummyColor  : SV_TARGET;
    float   Depth       : SV_DEPTH;
};

void psmain(VSOut input, out PSOut output)
{
    output.DummyColor = float4(1.f, 0.f, 1.f, 1.f);
    output.Depth = SampleTextureLevel(DepthCopy_Source, input.TexCoord, 0.f).r;
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
