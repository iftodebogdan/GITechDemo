#include "PostProcessingUtils.hlsli"
#include "Utils.hlsli"

TEXTURE_2D_RESOURCE(Bloom_Source); // The texture to be blurred

CBUFFER_RESOURCE(Bloom,
    GPU_float Strength;         // Intensity of bloom
    GPU_float Power;            // Exponent of bloom
    GPU_float4 TexSize;         // zw: normalized size of a texel
    GPU_int Kernel;             // Kernel size for current pass
    GPU_bool AdjustIntensity;   // Apply the effects of fBloomStrength and fBloomPower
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
void psmain(VSOut input, out float4 color : SV_TARGET)
{
    color = KawaseBlur(Bloom_Source, BloomParams.TexSize.zw, input.TexCoord, BloomParams.Kernel);

    if(BloomParams.AdjustIntensity)
        color = pow(abs(color), BloomParams.Power) * BloomParams.Strength;
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
