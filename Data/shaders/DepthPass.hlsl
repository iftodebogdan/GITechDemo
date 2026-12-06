#include "Utils.hlsli"

CBUFFER_RESOURCE(DepthPass,
    GPU_float4x4 WorldViewProjMat;
);

#ifdef HLSL
// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
float4 vsmain(float4 position : POSITION) : SV_POSITION
{
    float4 outputPosition = mul(DepthPassParams.WorldViewProjMat, position);
    PatchVSOutputPositionForHalfPixelOffset(outputPosition);
    return outputPosition;
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
float4 psmain(float4 position : SV_POSITION) : SV_TARGET
{
    return float4(1.f, 0.f, 1.f, 1.f);
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
