#include "Utils.hlsli"
#include "PostProcessingUtils.hlsli"

TEXTURE_2D_RESOURCE(ASCIIEffect_Source); // Source texture
TEXTURE_2D_RESOURCE(ASCIIEffect_ASCIIMap); // Character map
TEXTURE_2D_RESOURCE(ASCIIEffect_SourceMipChain); // Source texture with full mip chain

CBUFFER_RESOURCE(ASCIIEffect,
    GPU_float4 SourceTexSize;       // zw: size of source texture texel (1.f / xy)
    GPU_float4 OutputSize;          // zw: size of output texel (1.f / xy)
    GPU_float ResolutionDescaler;   // Determines output resolution (source resolution / 2^ResolutionDescaler)
    GPU_float Gamma;                // Adjust gamma for source image luminance
    GPU_bool UseColor;
);

#ifdef HLSL
struct VSOut
{
    float4 Position : SV_POSITION;
    float2 TexCoord : TEXCOORD0;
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
#define ASCII_MAP_LUT_KEY_COUNT (20) // Number of glyphs in the ASCII character map texture

void psmain(VSOut input, out float4 color : SV_TARGET)
{
    const float3 sourceMipChain = SampleTextureLevel(ASCIIEffect_SourceMipChain, input.TexCoord.xy, ASCIIEffectParams.ResolutionDescaler).rgb;
    const float sourceMipLuma = saturate(dot(sourceMipChain, PostProcessingUtils::LumaCoef));
    const float charMapLUTKey = floor(pow(sourceMipLuma, ASCIIEffectParams.Gamma) * (ASCII_MAP_LUT_KEY_COUNT - 1));
    const float2 charMapCoord = frac(input.TexCoord * ASCIIEffectParams.OutputSize.xy) / float2(ASCII_MAP_LUT_KEY_COUNT, 1) + float2(charMapLUTKey / ASCII_MAP_LUT_KEY_COUNT, 0);
    const float4 sourceColor = SampleTextureLevel(ASCIIEffect_Source, input.TexCoord, 0.f);
    const float sourceLuma = dot(sourceColor.rgb, PostProcessingUtils::LumaCoef);

    color = SampleTextureLevel(ASCIIEffect_ASCIIMap, charMapCoord, 0.f).r * (ASCIIEffectParams.UseColor ? sourceColor : sourceLuma);
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
