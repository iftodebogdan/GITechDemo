#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include "SceneGeometryPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

SceneGeometryPass::SceneGeometryPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

SceneGeometryPass::~SceneGeometryPass()
{}

void SceneGeometryPass::Update(const float fDeltaTime)
{}

void SceneGeometryPass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    ResourceManager* const ResMgr = RenderContext ? RenderContext->GetResourceManager() : nullptr;
    if (!RenderContext || !ResMgr)
        return;

    const bool zWriteEnabled = RenderContext->GetRenderStateManager()->GetZWriteEnabled();
    const Cmp zFunc = RenderContext->GetRenderStateManager()->GetZFunc();
    bool red, blue, green, alpha;
    RenderContext->GetRenderStateManager()->GetColorWriteEnabled(red, green, blue, alpha);

    // A depth prepass is useful if we have expensive pixel shaders in our
    // G-Buffer generation process. It allows us to avoid shading pixels
    // that eventually get overwritten by other pixels that have smaller
    // depth values. We are not fill-rate bound, so the depth prepass is disabled.
    if (RenderConfig::GBuffer::ZPrepass)
    {
        PUSH_PROFILE_MARKER("Z prepass");

        RenderContext->GetRenderStateManager()->SetColorWriteEnabled(false, false, false, false);

        // Draw solid objects
        DepthPassShader.Enable();

        for (unsigned int mesh = 0; mesh < SponzaScene.GetModel()->arrMesh.size(); mesh++)
        {
            const unsigned int matIdx = SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx;
            const s3dSampler2D diffuseTexHandle = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_DIFFUSE, matIdx);
            Synesthesia3D::Texture* const diffuseTex = ResMgr->GetTexture(diffuseTexHandle);
            const s3dByte* const texDiffuseData = diffuseTex->GetMipData();

            assert(diffuseTex->GetPixelFormat() == PF_X8R8G8B8 || diffuseTex->GetPixelFormat() == PF_A8R8G8B8);

            if (SponzaScene.GetModel()->arrMaterial[matIdx]->eAlphaMode == Synesthesia3D::Model::Material::AM_OPAQUE)
            {
                PUSH_PROFILE_MARKER(SponzaScene.GetModel()->arrMaterial[SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx]->szName.c_str());
                RenderContext->DrawVertexBuffer(SponzaScene.GetModel()->arrMesh[mesh]->pVertexBuffer);
                POP_PROFILE_MARKER();
            }
        }

        DepthPassShader.Disable();

        if (RenderConfig::GBuffer::DrawAlphaTestGeometry)
        {
            // Draw alpha test objects
            DepthPassAlphaTestShader.Enable();

            for (unsigned int mesh = 0; mesh < SponzaScene.GetModel()->arrMesh.size(); mesh++)
            {
                const unsigned int matIdx = SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx;
                const s3dSampler2D diffuseTexHandle = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_DIFFUSE, matIdx);
                Synesthesia3D::Texture* const diffuseTex = ResMgr->GetTexture(diffuseTexHandle);
                const s3dByte* const texDiffuseData = diffuseTex->GetMipData();

                if (SponzaScene.GetModel()->arrMaterial[matIdx]->eAlphaMode == Synesthesia3D::Model::Material::AM_MASK)
                {
                    HLSL::DepthPassAlphaTest_Diffuse = diffuseTexHandle;
                    DepthPassAlphaTestShader.CommitShaderInputs();

                    PUSH_PROFILE_MARKER(SponzaScene.GetModel()->arrMaterial[SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx]->szName.c_str());
                    RenderContext->DrawVertexBuffer(SponzaScene.GetModel()->arrMesh[mesh]->pVertexBuffer);
                    POP_PROFILE_MARKER();
                }
            }

            DepthPassAlphaTestShader.Disable();
        }

        RenderContext->GetRenderStateManager()->SetColorWriteEnabled(red, green, blue, alpha);
        RenderContext->GetRenderStateManager()->SetZWriteEnabled(false);
        RenderContext->GetRenderStateManager()->SetZFunc(CMP_EQUAL);

        POP_PROFILE_MARKER();

        PUSH_PROFILE_MARKER("Capture");
    }

    // A visibility test would be useful if we were CPU bound (or vertex bound).
    // However, there isn't a reason to do such an optimization for now, since the
    // scene isn't very big and we are mostly pixel bound.
    for (unsigned int mesh = 0; mesh < SponzaScene.GetModel()->arrMesh.size(); mesh++)
    {
        const unsigned int matIdx = SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx;
        const Synesthesia3D::Model::Material& material = *SponzaScene.GetModel()->arrMaterial[matIdx];

        // Alpha blending is not supported yet
        if (material.eAlphaMode == Synesthesia3D::Model::Material::AM_BLEND)
            continue;

        PUSH_PROFILE_MARKER(material.szName.c_str());

        const s3dSampler2D diffuseTex = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_DIFFUSE, matIdx);
        const s3dSampler2D normalTex = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_NORMALS, matIdx);
        const s3dSampler2D specTex = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_SPECULAR, matIdx);
        const s3dSampler2D metalnessTex = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_METALNESS, matIdx);
        const s3dSampler2D roughnessTex = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_ROUGHNESS, matIdx);

        if (diffuseTex)
        {
            RenderContext->GetResourceManager()->GetTexture(diffuseTex)->SetAnisotropy((unsigned int)RenderConfig::GBuffer::DiffuseAnisotropy);

            // Normally, we'd set diffuse textures to linearize sRGB when sampling in the GBuffer generation shader, but actually we want to keep non-linear sRGB data in the GBuffer.
            // The reason for this is that the albedo buffer is 8bpc and banding is a very real possibility. Keeping sRGB data up until we're actually using the data in calculations
            // (lighting code) allows us to maintain our light accumulation buffer free of quantization artifacts. We also need to set the albedo buffer as sRGB so that we actually
            // linearize the data when sampling from the GBuffer during the lighting phase. That is done in GBufferPass.cpp in the Update() function.
            // Kudos to VladC of FUN labs for pointing this out!

            // RenderContext->GetResourceManager()->GetTexture(diffuseTex)->SetSRGBEnabled(true);

            HLSL::GBufferGeneration_Diffuse = diffuseTex;
            HLSL::GBufferGeneration_Normal = normalTex;
            HLSL::GBufferGenerationParams->HasNormalMap = normalTex && RenderConfig::GBuffer::UseNormalMaps;

            // For Blinn-Phong BRDF
            HLSL::GBufferGeneration_Spec = specTex;
            HLSL::GBufferGenerationParams->HasSpecMap = (bool)specTex;
            HLSL::GBufferGenerationParams->SpecIntensity = material.fShininessStrength;

            // For Cook-Torrance BRDF
            HLSL::GBufferGeneration_MatType = metalnessTex;
            HLSL::GBufferGeneration_Roughness = roughnessTex;
            HLSL::GBufferGenerationParams->HasMetalnessMap = (bool)metalnessTex;
            HLSL::GBufferGenerationParams->HasRoughnessMap = (bool)roughnessTex;
            HLSL::GBufferGenerationParams->Metalness = material.fMetalness;
            HLSL::GBufferGenerationParams->Roughness = material.fRoughness;

            GBufferGenerationShader.Enable();
            RenderContext->DrawVertexBuffer(SponzaScene.GetModel()->arrMesh[mesh]->pVertexBuffer);
            GBufferGenerationShader.Disable();
        }

        POP_PROFILE_MARKER();
    }

    if (RenderConfig::GBuffer::ZPrepass)
    {
        RenderContext->GetRenderStateManager()->SetZWriteEnabled(zWriteEnabled);
        RenderContext->GetRenderStateManager()->SetZFunc(zFunc);
        POP_PROFILE_MARKER();
    }
}

void SceneGeometryPass::AllocateResources()
{

}

void SceneGeometryPass::ReleaseResources()
{

}
