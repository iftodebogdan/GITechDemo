// This define will modify the behaviour of the RSMApply() function so that 
// it is aware that we are in the apply pass (instead of the upscale pass).
#define RSM_APPLY_PASS (1)
#include "RSMCommon.hlsli"

TEXTURE_2D_RESOURCE(RSMApply_DepthBuffer);

CBUFFER_RESOURCE(RSMApply,
    GPU_bool ApplyReflectance;  // Off when the upscale pass does it instead
);

#ifdef HLSL
struct VSOut
{
    float4 Position :   SV_POSITION;
    float2 TexCoord :   TEXCOORD0;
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
void psmain(VSOut input, out float4 color : SV_TARGET)
{
    color = float4(0.f, 0.f, 0.f, 1.f);

    // Early depth test so that we don't shade
    // at the far plane (where the sky is drawn)
    const float depth = SampleTextureLevel(RSMApply_DepthBuffer, input.TexCoord, 0.f).r;
    DEPTH_KILL(depth, 1.f);

    ApplyRSM(input.TexCoord, depth, color);

    if (RSMApplyParams.ApplyReflectance)
        color.rgb *= GetRSMReflectance(input.TexCoord);
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
