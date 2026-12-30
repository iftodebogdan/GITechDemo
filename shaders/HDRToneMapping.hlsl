#include "SynesthesiaFramework/Common.hlsli"
#include "Utils.hlsli"
#include "PostProcessingUtils.hlsli"

TEXTURE_2D_RESOURCE(HDRToneMapping_SourceTexture);            // Source HDR texture
TEXTURE_2D_RESOURCE(HDRToneMapping_AvgLumaTexture);           // 1x1 average luma texture
TEXTURE_3D_RESOURCE(HDRToneMapping_ColorCorrectionTexture);   // Color correction texture

CBUFFER_RESOURCE(HDRToneMapping,
    GPU_float ExposureBias;      // Exposure amount
    GPU_float ShoulderStrength;  // = 0.15;
    GPU_float LinearStrength;    // = 0.50;
    GPU_float LinearAngle;       // = 0.10;
    GPU_float ToeStrength;       // = 0.20;
    GPU_float ToeNumerator;      // = 0.02;
    GPU_float ToeDenominator;    // = 0.30;
    GPU_float LinearWhite;       // = 11.2;
    GPU_float FrameTime;
    GPU_float FilmGrainAmount;
    GPU_bool ApplyColorCorrection;
    GPU_bool sRGBColorCorrectionTexture;
    GPU_float ColorCorrectionTextureSize;
);

#ifdef HLSL
struct VSOut
{
    float4  Position    :   SV_POSITION;
    float2  TexCoord    :   TEXCOORD0;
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
float3 ReinhardTonemap(const float3 color, const float avgLuma)
{
    return color / (1.f + avgLuma);
}

float3 DuikerOptimizedTonemap(const float3 color)
{
    float3 x = max(0, color - 0.004f);
    return (x * (6.2f * x + 0.5f)) / (x * (6.2f * x + 1.7f) + 0.06f);
}

//////////////////////////////////////////////////////////////////////////////
// Filmic tone mapping operator used in Uncharted 2                         //
// http://filmicgames.com/Downloads/GDC_2010/Uncharted2-Hdr-Lighting.pptx   //
//////////////////////////////////////////////////////////////////////////////
float3 FilmicTonemap(const float3 color)
{
    return
        (
            (
                color * (HDRToneMappingParams.ShoulderStrength * color + HDRToneMappingParams.LinearStrength * HDRToneMappingParams.LinearAngle)
                + HDRToneMappingParams.ToeStrength * HDRToneMappingParams.ToeNumerator
            ) /
            (
                color * (HDRToneMappingParams.ShoulderStrength * color + HDRToneMappingParams.LinearStrength)
                + HDRToneMappingParams.ToeStrength * HDRToneMappingParams.ToeDenominator
            )
        ) - HDRToneMappingParams.ToeNumerator / HDRToneMappingParams.ToeDenominator;
}

void psmain(VSOut input, out float4 color : SV_TARGET)
{
    //////////////////////////////////////////////////////////////////
    // Convert color from gamma space to linear space               //
    // http://http.developer.nvidia.com/GPUGems3/gpugems3_ch24.html //
    //////////////////////////////////////////////////////////////////

    // Linear gamma conversion done by SamplerState::SetSRGBEnabled()
    //float3 sourceColor = pow(abs(SampleTextureLevel(HDRToneMapping_SourceTexture, input.TexCoord, 0.f)), 2.2f).rgb;
    float3 sourceColor = SampleTextureLevel(HDRToneMapping_SourceTexture, input.TexCoord, 0.f).rgb;

    float avgLuma = SampleTextureLevel(HDRToneMapping_AvgLumaTexture, float2(0.5f, 0.5f), 0.f).r;
    sourceColor /= avgLuma;

    //////////////////////////////////////////
    // Apply tone mapping operator          //
    // http://filmicgames.com/archives/75   //
    //////////////////////////////////////////

    // Reinhard
    //float3 finalColor = ReinhardTonemap(sourceColor * HDRToneMappingParams.ExposureBias, avgLuma);

    // Duiker
    //float3 finalColor = DuikerOptimizedTonemap(sourceColor * HDRToneMappingParams.ExposureBias);

    // Uncharted 2
    float3 finalColor = FilmicTonemap(sourceColor * HDRToneMappingParams.ExposureBias);
    const float3 whiteScale = rcp(FilmicTonemap(HDRToneMappingParams.LinearWhite));
    finalColor *= whiteScale;

    // Color correction
    if(HDRToneMappingParams.ApplyColorCorrection)
    {
        // NB: For an sRGB encoded texture, the result is converted back to linear space by SamplerState::SetSRGBEnabled()
        float3 tableCoord = saturate(finalColor);
        if(HDRToneMappingParams.sRGBColorCorrectionTexture)
            tableCoord = LinearToSRGB(tableCoord);

        const float size = HDRToneMappingParams.ColorCorrectionTextureSize;
        finalColor = SampleTextureLevel(HDRToneMapping_ColorCorrectionTexture, (tableCoord * (size - 1.f) + 0.5f) / size, 0.f).rgb;
    }

    // Convert back to gamma space (not required for Duiker tonemap)
    // NB: Gamma correction done by RenderState::SetSRGBWriteEnabled()
    //color = float4(pow(abs(finalColor), 1.f / 2.2f), 1);
    // Encode gamma-corrected luma in the alpha channel for FXAA
    color = float4(finalColor, pow(abs(dot(finalColor, PostProcessingUtils::LumaCoef)), 1.f / 2.2f));

    // Film grain needs to be applied after tonemapping, so as not to be affected by exposure variance
    if(HDRToneMappingParams.FilmGrainAmount > 0.f)
        color.rgb += (frac(sin(dot(input.TexCoord + float2(HDRToneMappingParams.FrameTime, HDRToneMappingParams.FrameTime), float2(12.9898f, 78.233f))) * 43758.5453f) * 2.f - 1.f) * HDRToneMappingParams.FilmGrainAmount;
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL