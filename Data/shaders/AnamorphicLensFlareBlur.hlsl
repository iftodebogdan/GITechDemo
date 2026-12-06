#include "PostProcessingUtils.hlsli"
#include "Utils.hlsli"

TEXTURE_2D_RESOURCE(AnamorphicLensFlareBlur_Source);  // The texture to be blurred

CBUFFER_RESOURCE(AnamorphicLensFlareBlur,
    GPU_float4 TexSize;     // zw: normalized size of texel
    GPU_int Kernel;          // Kernel size for current pass
);

#ifdef HLSL
struct VSOut
{
    float4  Position    :   SV_POSITION;
    float2  TexCoord    :   TEXCOORD0;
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
float4 KawaseBlurAnamorphic(const Sampler2D texSource, const float2 texelSize, const float2 texCoord, const int kernel)
{
    float4 color = float4(0.f, 0.f, 0.f, 0.f);

    UNROLL for (int i = -1; i <= 1; i += 2)
    {
        UNROLL for (int j = -1; j <= 1; j += 2)
        {
            const float2 texelOffset = texelSize * float2(i, j);
            const float2 sampleCenter = texCoord + texelOffset * 0.5f + texelOffset * (kernel + 0.5f) * float2(1.f, 0.f);

            UNROLL for (int x = -1; x <= 1; x += 2)
                UNROLL for (int y = -1; y <= 1; y += 2)
                    color += SampleTextureLevel(texSource, sampleCenter + texelSize * 0.5f * float2(x, y), 0.f);
        }
    }

    return color * 0.0625f;
}

void psmain(VSOut input, out float4 color : SV_TARGET)
{
    color = KawaseBlurAnamorphic(AnamorphicLensFlareBlur_Source, AnamorphicLensFlareBlurParams.TexSize.zw, input.TexCoord, AnamorphicLensFlareBlurParams.Kernel);
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL