#include "BRDFUtils.hlsli"

TEXTURE_CUBE_RESOURCE(Skybox_SkyCube);   // Sky cubemap

CBUFFER_RESOURCE(Skybox,
    GPU_float4x4 SkyViewProjMat;
    GPU_float SunRadius;     // Determines sun radius
    GPU_float SunBrightness; // Determines sun brightness
);

#ifdef HLSL
struct VSOut
{
    float4 Position   :   SV_POSITION;
    float3 TexCoord   :   TEXCOORD0;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
void vsmain(float4 position : POSITION, out VSOut output)
{
    output.Position   =   mul(SkyboxParams.SkyViewProjMat, position);
    output.Position.z =   output.Position.w; // Position sky at far plane
    output.TexCoord   =   normalize(position.xyz);

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
void psmain(VSOut input, out float4 color : SV_TARGET)
{
    // Do a dot product of the view direciton and the sunlight direction
    const float3 sunDir = normalize(-BRDFParams.LightDir);
    const float sunDot  = dot(normalize(input.TexCoord), sunDir);

    color  = SampleTexture(Skybox_SkyCube, input.TexCoord);
    color += pow(max(0.f, sunDot), SkyboxParams.SunRadius) * SkyboxParams.SunBrightness;
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
