#include "stdafx.h"

#include <algorithm>

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/Profiler.h>

#include "PBRMaterialTestPass.h"
#include "AppResources.h"
#include "PBRMaterial.h"
using namespace GITechDemoApp;

PBRMaterialTestPass::PBRMaterialTestPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

PBRMaterialTestPass::~PBRMaterialTestPass()
{}

void PBRMaterialTestPass::Update(const float fDeltaTime)
{

}

void PBRMaterialTestPass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    GBuffer.Enable();

    ThreadSafeList<RenderResource*>::Reader arrRenderResourceListReader = RenderResource::GetResourceList().GetReader();
    const vector<RenderResource*>& tRenderResourceList = arrRenderResourceListReader.GetList();
    const unsigned int pbrMaterialCount = (unsigned int)std::count_if(tRenderResourceList.begin(), tRenderResourceList.end(),
        [](RenderResource* const resource) { return resource->GetResourceType() == PBRMaterial::RES_PBR_MATERIAL; });

    for (unsigned int resIdx = 0, pbrMatIdx = 0; resIdx < tRenderResourceList.size(); resIdx++)
    {
        if (tRenderResourceList[resIdx] && tRenderResourceList[resIdx]->GetResourceType() == PBRMaterial::RES_PBR_MATERIAL)
        {
            const PBRMaterial* const pbrMaterial = (PBRMaterial*)tRenderResourceList[resIdx];

            PUSH_PROFILE_MARKER(pbrMaterial->GetDesc());

            // Update matrices
            HLSL::FrameParams->WorldMat = CalculateWorldMatrixForSphereIdx(pbrMatIdx++, pbrMaterialCount);
            HLSL::GBufferGenerationParams->WorldViewMat = HLSL::BRDFParams->ViewMat * HLSL::FrameParams->WorldMat;
            HLSL::GBufferGenerationParams->WorldViewProjMat = HLSL::FrameParams->ProjMat * HLSL::GBufferGenerationParams->WorldViewMat;
            HLSL::DepthPassAlphaTestParams->WorldViewProjMat = HLSL::FrameParams->ProjMat * HLSL::GBufferGenerationParams->WorldViewMat;
            HLSL::DepthPassParams->WorldViewProjMat = HLSL::FrameParams->ProjMat * HLSL::GBufferGenerationParams->WorldViewMat;

            const s3dSampler2D diffuseTex = pbrMaterial->GetTextureHandle(PBRMaterial::PBRTT_ALBEDO);
            const s3dSampler2D normalTex = pbrMaterial->GetTextureHandle(PBRMaterial::PBRTT_NORMAL);
            const s3dSampler2D matTex = pbrMaterial->GetTextureHandle(PBRMaterial::PBRTT_MATERIAL);
            const s3dSampler2D roughnessTex = pbrMaterial->GetTextureHandle(PBRMaterial::PBRTT_ROUGHNESS);

            if (diffuseTex && normalTex && matTex && roughnessTex)
            {
                // Reset texture states
                for (unsigned int i = 0; i < PBRMaterial::PBRTT_MAX; i++)
                {
                    pbrMaterial->GetTexture((PBRMaterial::PBRTextureType)i)->SetAnisotropy(1u);
                    pbrMaterial->GetTexture((PBRMaterial::PBRTextureType)i)->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);
                }
                pbrMaterial->GetTexture(PBRMaterial::PBRTT_ALBEDO)->SetAnisotropy((unsigned int)RenderConfig::GBuffer::DiffuseAnisotropy);

                HLSL::GBufferGeneration_Diffuse = diffuseTex;
                HLSL::GBufferGeneration_Normal = normalTex;
                HLSL::GBufferGenerationParams->HasNormalMap = normalTex && RenderConfig::GBuffer::UseNormalMaps;

                // For Blinn-Phong BRDF
                HLSL::GBufferGeneration_Spec = roughnessTex;
                HLSL::GBufferGenerationParams->HasSpecMap = true;

                // For Cook-Torrance BRDF
                HLSL::GBufferGeneration_MatType = matTex;
                HLSL::GBufferGeneration_Roughness = roughnessTex;
                HLSL::GBufferGenerationParams->HasMetalnessMap = true;
                HLSL::GBufferGenerationParams->HasRoughnessMap = true;
                HLSL::GBufferGenerationParams->Metalness = 1.f;
                HLSL::GBufferGenerationParams->Roughness = 1.f;

                GBufferGenerationShader.Enable();

                // It should have only one mesh, but in case we ever change that...
                for (unsigned int mesh = 0; mesh < SphereModel.GetModel()->arrMesh.size(); mesh++)
                    RenderContext->DrawVertexBuffer(SphereModel.GetModel()->arrMesh[mesh]->pVertexBuffer);

                GBufferGenerationShader.Disable();
            }

            POP_PROFILE_MARKER();
        }
    }

    GBuffer.Disable();
}

glm::mat4 PBRMaterialTestPass::CalculateWorldMatrixForSphereIdx(const unsigned int idx, const unsigned int total)
{
    // Do some prerequisite calculations for araging the spheres on a grid
    const unsigned int sphereRowCount = total / 10; // sqrt(g_nPBRMaterialDescriptionCount);
    const unsigned int sphereColCount = (unsigned int)std::ceil((float)total / (float)sphereRowCount);

    // Tuned for exactly 20 spheres
    const float sphereSize = 50.f;
    const float sphereSpacingX = 185.f;
    const float sphereSpacingY = 485.f;
    const float sphereOffsetX = 165.f;
    const float sphereOffsetY = 200.f;
    const float sphereOffsetOddX = -15.f;

    // Calculate a position for the current sphere
    const unsigned int sphereRowIdx = idx / sphereColCount;
    const unsigned int sphereColIdx = idx % sphereColCount;
    const glm::vec3 sphereWorldPos = glm::vec3(
        ((float)sphereColIdx - (float)sphereColCount * 0.5f) * sphereSpacingX + sphereOffsetX + (idx % 2 ? sphereOffsetOddX : 0.f),
        600.f,// AppConfig::Scene::WorldSpaceAABB.vMax.y + 100.f,
        ((float)sphereRowIdx - (float)sphereRowCount * 0.5f) * sphereSpacingY + sphereOffsetY
    );

    return glm::scale(glm::translate(glm::identity<glm::mat4>(), sphereWorldPos), glm::vec3(sphereSize));
}

void PBRMaterialTestPass::AllocateResources()
{

}

void PBRMaterialTestPass::ReleaseResources()
{

}
