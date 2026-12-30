#include "PostProcessingUtils.hlsli"
#include "Utils.hlsli"

TEXTURE_2D_RESOURCE(MotionBlur_Source);      // Color texture
TEXTURE_2D_RESOURCE(MotionBlur_DepthBuffer); // Depth buffer

CBUFFER_RESOURCE(MotionBlur,
    GPU_float NumSamples;           // The number of samples along the velocity vector
    GPU_float FrameTime;            // Frame duration
    GPU_float Intensity;            // Intensity of the motion blur effect
);

#ifdef HLSL
struct VSOut
{
    float4  Position  : SV_POSITION;
    float2  TexCoord  : TEXCOORD0;
    float2  ScreenPos : TEXCOORD1;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
void vsmain(float4 position : POSITION, out VSOut output)
{
    output.Position = position;
    output.TexCoord = position.xy * float2(0.5f, -0.5f) + float2(0.5f, 0.5f);
    output.ScreenPos = position.xy;

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
void psmain(VSOut input, out float4 color : SV_TARGET)
{
    //////////////////////////////////////////////////////////////////
    // Motion blur effect                                           //
    // http://http.developer.nvidia.com/GPUGems3/gpugems3_ch27.html //
    //////////////////////////////////////////////////////////////////

    color = float4(0.f, 0.f, 0.f, 1.f);

    // Compute NDC space position
    const float depth = SampleTextureLevel(MotionBlur_DepthBuffer, input.TexCoord, 0.f).r;
    const float4 NDCPos = float4(input.ScreenPos, depth, 1.f);

    // Compute world space position
    const float4 worldPosPreW = mul(FrameParams.InvViewProjMat, NDCPos);
    const float4 worldPos = worldPosPreW / worldPosPreW.w;

    // Compute last frame NDC space position
    const float4 prevNDCPosPreW = mul(FrameParams.PrevViewProjMat, worldPos);
    const float4 prevNDCPos = prevNDCPosPreW / prevNDCPosPreW.w;

    // Compute pixel velocity
    const float2 NDCSpeed = (NDCPos.xy - prevNDCPos.xy) / MotionBlurParams.FrameTime; // Speed (NDC units / s)

    float2 velocity = NDCSpeed
        * float2(1.f, -1.f)             // Y points up in NDC, but down in texture coordinates
        * MotionBlurParams.Intensity    // Scale velocity by intensity value
        / MotionBlurParams.NumSamples;  // Divide by the number of samples (so that there would be no
                                        // change in perceived intensity if sample count varies)

    // Clamp it so as not to ruin the effect at high speed
    velocity = normalize(velocity) * clamp(length(velocity), 0.f, 0.01f);

    // Sample along the velocity vector and average the result
    for (int i = 0; i < MotionBlurParams.NumSamples; i++)
    {
        color.rgb += SampleTextureLevel(MotionBlur_Source, input.TexCoord + velocity * i, 0.f).rgb;
    }

    color.rgb /= MotionBlurParams.NumSamples;
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
