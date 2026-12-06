#include "Utils.hlsli"
#include "PostProcessingUtils.hlsli"

TEXTURE_1D_RESOURCE(SphericalLensFlareFeatures_GhostColorLUT);
TEXTURE_2D_RESOURCE(SphericalLensFlareFeatures_Source);

CBUFFER_RESOURCE(SphericalLensFlareFeatures,
    GPU_float4 TexSize; // zw: size of source texture texel

    // Ghost features
    GPU_float GhostSamples;
    GPU_float GhostDispersal;
    GPU_float GhostRadialWeightExp;

    // Halo feature
    GPU_float HaloSize;
    GPU_float HaloRadialWeightExp;

    // Chromatic aberration feature
    GPU_bool ChromaShift;
    GPU_float ShiftFactor;
);

#ifdef HLSL
struct VSOut
{
    float4  Position          :   SV_POSITION;
    float2  TexCoord          :   TEXCOORD0;
    float2  FlippedTexCoord   :   TEXCOORD1;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
void vsmain(float4 position : POSITION, float2 texCoord : TEXCOORD, out VSOut output)
{
    output.Position = position;
    output.TexCoord = position.xy * float2(0.5f, -0.5f) + float2(0.5f, 0.5f);
    // Flip texture coordinates horizontally/vertically
    output.FlippedTexCoord = float2(1.f, 1.f) - output.TexCoord;

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
// Replacement for SampleTexture() which adds a
// chromatic aberration effect to texture samples
float4 FetchChromaShiftedTextureSample(Sampler2D tex, float2 texCoord)
{
    if (SphericalLensFlareFeaturesParams.ChromaShift)
    {
        const float3 shiftAmount = float3(
            -SphericalLensFlareFeaturesParams.TexSize.z * SphericalLensFlareFeaturesParams.ShiftFactor,
            0.f,
            SphericalLensFlareFeaturesParams.TexSize.z * SphericalLensFlareFeaturesParams.ShiftFactor);
        const float2 dir = normalize(float2(0.5f, 0.5f) - texCoord);
        return float4(
            SampleTextureLevel(tex, texCoord + dir * shiftAmount.r, 0.f).r,
            SampleTextureLevel(tex, texCoord + dir * shiftAmount.g, 0.f).g,
            SampleTextureLevel(tex, texCoord + dir * shiftAmount.b, 0.f).b,
            1.f);
    }
    else
        return SampleTextureLevel(tex, texCoord, 0.f);
}

void psmain(VSOut input, out float4 color : SV_TARGET)
{
    //////////////////////////////////////////////////////////////////////////////
    // Lens flare effect                                                        //
    // http://john-chapman-graphics.blogspot.ro/2013/02/pseudo-lens-flare.html  //
    //////////////////////////////////////////////////////////////////////////////

    color = float4(0.f, 0.f, 0.f, 1.f);

    // Ghost vector to image center
    const float2 ghostVec = (float2(0.5f, 0.5f) - input.FlippedTexCoord) * SphericalLensFlareFeaturesParams.GhostDispersal;

    // Generate ghost features
    for (int i = 0; i < SphericalLensFlareFeaturesParams.GhostSamples; i++)
    {
        const float2 offset = input.FlippedTexCoord + ghostVec * float(i);
        const float ghostWeight =
            pow(abs(1.f -
                length(float2(0.5f, 0.5f) - offset) /
                length(float2(0.5f, 0.5f))),
                SphericalLensFlareFeaturesParams.GhostRadialWeightExp);
        color.rgb += FetchChromaShiftedTextureSample(SphericalLensFlareFeatures_Source, offset).rgb * ghostWeight;
    }

    // Adjust ghosts' color using a LUT
    color.rgb *= SampleTexture(SphericalLensFlareFeatures_GhostColorLUT, length(float2(0.5f, 0.5f) - input.FlippedTexCoord) / length(float2(0.5f, 0.5f))).rgb;

    // Generate halo feature
    const float2 haloVec = normalize(ghostVec) * SphericalLensFlareFeaturesParams.HaloSize;
    const float haloWeight =
        pow(abs(1.f -
            length(
                float2(0.5f, 0.5f) -
                (input.FlippedTexCoord + haloVec)
                ) /
            length(float2(0.5f, 0.5f))),
            SphericalLensFlareFeaturesParams.HaloRadialWeightExp);
    color.rgb += FetchChromaShiftedTextureSample(SphericalLensFlareFeatures_Source, input.FlippedTexCoord + haloVec).rgb * haloWeight;
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL