#include "Utils.hlsli"
#include "PostProcessingUtils.hlsli"

TEXTURE_2D_RESOURCE(ColorCopy_SourceTexture); // The texture to be copied

CBUFFER_RESOURCE(ColorCopy,
    GPU_bool SingleChannelCopy;
    GPU_bool ApplyTonemap;
    GPU_float4 CustomColorModulator;
);

#ifdef HLSL
struct VSOut
{
    float4  Position  :   SV_POSITION;
    float2  TexCoord  :   TEXCOORD0;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
void vsmain(float4 position : POSITION, float2 texCoord : TEXCOORD, out VSOut output)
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
    // Simple color texture copy onto a color render target
    if (ColorCopyParams.SingleChannelCopy)
    {
        // For use with single channel textures (e.g. SSAO buffer)
        color = SampleTextureLevel(ColorCopy_SourceTexture, input.TexCoord, 0.f).rrrr;
    }
    else
    {
        color = SampleTextureLevel(ColorCopy_SourceTexture, input.TexCoord, 0.f);
    }

    color *= ColorCopyParams.CustomColorModulator;

    // Tonemapping, mainly used by SSR to prevent specular highlights
    // from ruining mip chain of light accumulation buffer.
    if (ColorCopyParams.ApplyTonemap)
    {
        color.rgb /= (1.f + dot(PostProcessingUtils::LumaCoef, color.rgb));
        color.rgb = saturate(color.rgb);
    }
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
