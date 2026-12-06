#include "Utils.hlsli"

TEXTURE_1D_RESOURCE(UI_Texture1D);
TEXTURE_2D_RESOURCE(UI_Texture2D); // Usually font texture
TEXTURE_3D_RESOURCE(UI_Texture3D);
TEXTURE_CUBE_RESOURCE(UI_TextureCube);

CBUFFER_RESOURCE(UI,
    GPU_float4x4 UIProjMat;
    GPU_uint TextureSwitch;
    GPU_uint MipLevel;
    GPU_uint FaceIdx;
    GPU_float DepthSlice;
);

#ifdef HLSL
struct VSOut
{
    float4  Position  :   SV_POSITION;
    float2  TexCoord  :   TEXCOORD0;
    float4  Color     :   COLOR;
};

// Vertex shader /////////////////////////////////////////////////
#ifdef VERTEX
void vsmain(float2 position : POSITION, float4 color : COLOR, float2 texCoord : TEXCOORD, out VSOut output)
{
    output.Position = mul(UIParams.UIProjMat, float4(position, 0.f, 1.f));
    output.TexCoord = texCoord;
    output.Color = color;

    PatchVSOutputPositionForHalfPixelOffset(output.Position);
}
#endif // VERTEX
////////////////////////////////////////////////////////////////////

// Pixel shader ///////////////////////////////////////////////////
#ifdef PIXEL
void psmain(VSOut input, out float4 color : SV_TARGET)
{
    switch (UIParams.TextureSwitch)
    {
    case 1:
        color = SampleTextureLevel(UI_Texture1D, input.TexCoord.x, UIParams.MipLevel) * input.Color; break;
    case 2:
        color = SampleTextureLevel(UI_Texture2D, input.TexCoord, UIParams.MipLevel) * input.Color; break;
    case 3:
        color = SampleTextureLevel(UI_Texture3D, float3(input.TexCoord, UIParams.DepthSlice), UIParams.MipLevel) * input.Color; break;
    case 4:
    {
        const float2 cubeUV = input.TexCoord * 2.f - 1.f;
        switch (UIParams.FaceIdx)
        {
        default:
        case 0:
            color = SampleTextureLevel(UI_TextureCube, float3(-1.f, cubeUV.yx * float2(-1.f, 1.f)), UIParams.MipLevel) * input.Color; break;
        case 1:
            color = SampleTextureLevel(UI_TextureCube, float3(cubeUV.x, 1.f, cubeUV.y), UIParams.MipLevel) * input.Color; break;
        case 2:
            color = SampleTextureLevel(UI_TextureCube, float3(cubeUV.x, -1.f, -cubeUV.y), UIParams.MipLevel) * input.Color; break;
        case 3:
            color = SampleTextureLevel(UI_TextureCube, float3(cubeUV * float2(1.f, -1.f), 1.f), UIParams.MipLevel) * input.Color; break;
        case 4:
            color = SampleTextureLevel(UI_TextureCube, float3(1.f, -cubeUV.yx), UIParams.MipLevel) * input.Color; break;
        case 5:
            color = SampleTextureLevel(UI_TextureCube, float3(-cubeUV, -1.f), UIParams.MipLevel) * input.Color; break;
        };
        break;
    }
    default:
        color = input.Color; break;
    };
}
#endif // PIXEL
////////////////////////////////////////////////////////////////////
#endif // HLSL
