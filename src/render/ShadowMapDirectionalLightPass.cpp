#include "stdafx.h"

#include <algorithm>

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/VertexBuffer.h>
#include <Synesthesia3D/VertexFormat.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include <SynesthesiaFramework/utils/Projection.h>
using namespace SynesthesiaFramework;

#include "ShadowMapDirectionalLightPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"
#include "PBRMaterial.h"
#include "PBRMaterialTestPass.h"

namespace GITechDemoApp
{
    // The vertices corresponding to D3D9's clip space cuboid
    // used when partitioning the view frustum for CSM
    const glm::vec4 cuboidVerts[] =
    {
        glm::vec4(-1.f,  1.f,   1.f,    1.f),
        glm::vec4( 1.f,  1.f,   1.f,    1.f),
        glm::vec4(-1.f, -1.f,   1.f,    1.f),
        glm::vec4( 1.f, -1.f,   1.f,    1.f),
        glm::vec4(-1.f,  1.f,   0.f,    1.f),
        glm::vec4( 1.f,  1.f,   0.f,    1.f),
        glm::vec4(-1.f, -1.f,   0.f,    1.f),
        glm::vec4( 1.f, -1.f,   0.f,    1.f)
    };
    ////////////////////////////////////
}

ShadowMapDirectionalLightPass::ShadowMapDirectionalLightPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

ShadowMapDirectionalLightPass::~ShadowMapDirectionalLightPass()
{}

void ShadowMapDirectionalLightPass::UpdateSceneAABB()
{
    // Calculate the scene's AABB
    // This will be used later when calculating the cascade bounds for the CSM
    RenderConfig::Scene::WorldSpaceAABB = BoundingBox();
    for (unsigned int mesh = 0; mesh < SponzaScene.GetModel()->arrMesh.size(); mesh++)
    {
        const VertexBuffer* const vb = SponzaScene.GetModel()->arrMesh[mesh]->pVertexBuffer;
        for (unsigned int vert = 0; vert < vb->GetElementCount(); vert++)
            RenderConfig::Scene::WorldSpaceAABB.Extend(vb->Position<glm::vec3>(vert));
    }
}

void ShadowMapDirectionalLightPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    ResourceMgr->GetTexture(ShadowMapDir.GetRenderTarget()->GetDepthBuffer())->SetAddressingMode(SAM_BORDER);
    ResourceMgr->GetTexture(ShadowMapDir.GetRenderTarget()->GetDepthBuffer())->SetBorderColor(glm::vec4(1.f, 1.f, 1.f, 1.f));

    // Calculate directional light camera view matrix
    glm::vec3 zAxis = glm::normalize(RenderConfig::DirectionalLight::LightDir);
    // Use the previous frame's up vector to avoid
    // the camera making sudden jumps when rolling over
    static glm::vec3 upVec = abs(zAxis[1]) == 1.f ? glm::vec3(0.f, 0.f, 1.f) : glm::vec3(0.f, 1.f, 0.f);
    glm::vec3 xAxis = glm::normalize(glm::cross(upVec, zAxis));
    glm::vec3 yAxis = glm::cross(zAxis, xAxis);
    upVec = yAxis;
    HLSL::FrameParams->DirectionalLightViewMat = glm::mat4(glm::transpose(glm::mat3(xAxis, yAxis, zAxis)));
    HLSL::FrameParams->LightWorldViewMat = HLSL::FrameParams->DirectionalLightViewMat * HLSL::FrameParams->WorldMat;
    HLSL::FrameParams->InvLightViewMat = glm::inverse(HLSL::FrameParams->DirectionalLightViewMat);
    HLSL::FrameParams->ScreenToLightViewMat = HLSL::FrameParams->DirectionalLightViewMat * HLSL::FrameParams->InvViewProjMat;

    // Calculate the projection matrices for all shadow map cascades
    // Start with converting the scene AABB to a light view space OBB
    // and then calculating its light view space AABB
    const BoundingBox& worldBox = RenderConfig::Scene::WorldSpaceAABB;
    const glm::vec3 aabbVerts[8] =
    {
        worldBox.vMin,
        glm::vec3(worldBox.vMin.x, worldBox.vMin.y, worldBox.vMax.z),
        glm::vec3(worldBox.vMax.x, worldBox.vMin.y, worldBox.vMax.z),
        glm::vec3(worldBox.vMax.x, worldBox.vMin.y, worldBox.vMin.z),
        glm::vec3(worldBox.vMin.x, worldBox.vMax.y, worldBox.vMin.z),
        glm::vec3(worldBox.vMin.x, worldBox.vMax.y, worldBox.vMax.z),
        glm::vec3(worldBox.vMax.x, worldBox.vMax.y, worldBox.vMin.z),
        worldBox.vMax
    };
    // This is the scene AABB in light view space (which is actually the view frustum of the
    // directional light camera) aproximated from the scene's light view space OBB
    RenderConfig::Scene::LightSpaceAABB = BoundingBox();
    for (const glm::vec3& vert : aabbVerts)
        RenderConfig::Scene::LightSpaceAABB.Extend(glm::mat3(HLSL::FrameParams->LightWorldViewMat) * vert);

    // Calculate each cascade properties
    for (unsigned int cascade = 0; cascade < HLSL::CSM::CascadeCount; cascade++)
    {
        // This is the part of the viewer's view frustum corresponding to the view frustum of the current cascade
        BoundingBox ViewFrustumPartitionLightSpaceAABB;

        // Partition the viewer's view frustum (the can be viewed as Z slices into the view frustum)
        // This formula is derived from Nvidia's paper on Cascaded Shadow Maps:
        // http://developer.download.nvidia.com/SDK/10.5/opengl/src/cascaded_shadow_maps/doc/cascaded_shadow_maps.pdf
        glm::vec4 partitionNear(0.f, 0.f, 0.f, 1.f);
        glm::vec4 partitionFar(0.f, 0.f, 0.f, 1.f);

        partitionNear[2] = std::lerp(
            RenderConfig::Camera::ZNear + ((float)cascade / HLSL::CSM::CascadeCount)*(RenderConfig::CascadedShadowMaps::MaxViewDepth - (float)HLSL::PostProcessingParams->ZNear),
            RenderConfig::Camera::ZNear * powf(RenderConfig::CascadedShadowMaps::MaxViewDepth / (float)HLSL::PostProcessingParams->ZNear, (float)cascade / HLSL::CSM::CascadeCount),
            RenderConfig::CascadedShadowMaps::SplitFactor);

        partitionFar[2] = std::lerp(
            RenderConfig::Camera::ZNear + (((float)cascade + 1.f) / HLSL::CSM::CascadeCount)*(RenderConfig::CascadedShadowMaps::MaxViewDepth - (float)HLSL::PostProcessingParams->ZNear),
            RenderConfig::Camera::ZNear * powf(RenderConfig::CascadedShadowMaps::MaxViewDepth / (float)HLSL::PostProcessingParams->ZNear, ((float)cascade + 1.f) / HLSL::CSM::CascadeCount),
            RenderConfig::CascadedShadowMaps::SplitFactor);

        // Calculate the partition's depth in projective space (viewer camera, i.e. perspective projection)
        partitionNear = HLSL::FrameParams->ProjMat * partitionNear;
        partitionNear /= partitionNear[3]; // w-divide
        partitionFar = HLSL::FrameParams->ProjMat * partitionFar;
        partitionFar /= partitionFar[3]; // w-divide

        for (unsigned int vert = 0; vert < 8; vert++)
        {
            // Calculate the vertices of each view frustum partition (in clip space)
            glm::vec4 partitionVert = cuboidVerts[vert];
            if (partitionVert[2] == 0.f)
                partitionVert[2] = partitionNear[2];
            else if (partitionVert[2] == 1.f)
                partitionVert[2] = partitionFar[2];

            // Calculate the current partition's vertices in world space coordinates,
            // then apply the directional light camera's view matrix in order to
            // obtain the light view space coordinates of the partitioned view frustum.
            // This is the light view space OBB of the current view frustum partition.
            glm::vec4 viewFrustumVertPreW = HLSL::FrameParams->InvViewProjMat * partitionVert;
            glm::vec4 viewFrustumVertPostW = viewFrustumVertPreW / viewFrustumVertPreW[3];
            glm::vec3 wsFrustumVert = glm::vec3(viewFrustumVertPostW);
            glm::vec3 lsFrustumVerts = glm::mat3(HLSL::FrameParams->DirectionalLightViewMat) * wsFrustumVert;

            // Calculate a light view space AABB from the light view space OBB of this view frustum partition.
            // In other words, this light view space AABB is the view frustum (light view space)
            // of the current cascade, encompassing the part of the world that the viewer
            // sees which is sufficiently far/near to the viewer's camera so as to
            // be considered valid for rendering into the current shadow map cascade.
            ViewFrustumPartitionLightSpaceAABB.Extend(lsFrustumVerts);
        }

        // Enlarge the light view frustum in order to avoid PCF shadow sampling from
        // sampling outside of a shadow map cascade
        const unsigned int cascadesPerRow = (unsigned int)std::ceil(std::sqrt((float)HLSL::CSM::CascadeCount));
        const unsigned int cascadeSize = RenderConfig::CascadedShadowMaps::ShadowMapSize[0] / cascadesPerRow;
        float pcfScale = (float)RenderConfig::CascadedShadowMaps::PCFMaxSampleCount * 0.5f * sqrt(2.f) / (float)cascadeSize;
        glm::vec3 aabbDiag = ViewFrustumPartitionLightSpaceAABB.vMax - ViewFrustumPartitionLightSpaceAABB.vMin;
        glm::vec2 offsetForPCF = glm::vec2(aabbDiag[0], aabbDiag[1]) * pcfScale;

        // Snap the ortographic projection to texel-sized increments in order to prevent shadow edges from jittering.
        // However, because we're tightly fitting the cascade around the view frustum, jittering will still be
        // present when rotating the camera, but not when zooming or strafing.
        glm::vec2 worldUnitsPerTexel = glm::vec2(
            ViewFrustumPartitionLightSpaceAABB.vMax.x - ViewFrustumPartitionLightSpaceAABB.vMin.x + 2.f * offsetForPCF[0],
            ViewFrustumPartitionLightSpaceAABB.vMax.y - ViewFrustumPartitionLightSpaceAABB.vMin.y + 2.f * offsetForPCF[1]) /
            std::floor((float)RenderConfig::CascadedShadowMaps::ShadowMapSize[0] / std::ceil(std::sqrt((float)HLSL::CSM::CascadeCount))/*cascades per row*/);

        // Calculate the projection matrix for the current shadow map cascade
        HLSL::CSMParams->CascadeProjMat[cascade] = glm::orthoLH_ZO(
            std::floor((ViewFrustumPartitionLightSpaceAABB.vMin.x - offsetForPCF.x) / worldUnitsPerTexel.x) * worldUnitsPerTexel.x,
            std::ceil((ViewFrustumPartitionLightSpaceAABB.vMax.x + offsetForPCF.x) / worldUnitsPerTexel.x) * worldUnitsPerTexel.x,
            std::floor((ViewFrustumPartitionLightSpaceAABB.vMin.y - offsetForPCF.y) / worldUnitsPerTexel.y) * worldUnitsPerTexel.y,
            std::ceil((ViewFrustumPartitionLightSpaceAABB.vMax.y + offsetForPCF.y) / worldUnitsPerTexel.y) * worldUnitsPerTexel.y,
            RenderConfig::Scene::LightSpaceAABB.vMin.z, RenderConfig::Scene::LightSpaceAABB.vMax.z);

        HLSL::CSMParams->CascadeBlendSize = RenderConfig::CascadedShadowMaps::CascadeBlendSize;

        // Store the light space coordinates of the bounds of the current shadow map cascade
        HLSL::CSMParams->CascadeBoundsMin[cascade] = glm::vec2(ViewFrustumPartitionLightSpaceAABB.vMin.x, ViewFrustumPartitionLightSpaceAABB.vMin.y);
        HLSL::CSMParams->CascadeBoundsMax[cascade] = glm::vec2(ViewFrustumPartitionLightSpaceAABB.vMax.x, ViewFrustumPartitionLightSpaceAABB.vMax.y);

        // Calculate the current shadow map cascade's corresponding composite matrices
        HLSL::FrameParams->DirectionalLightViewProjMat[cascade] = HLSL::CSMParams->CascadeProjMat[cascade] * HLSL::FrameParams->DirectionalLightViewMat;
        HLSL::FrameParams->DirectionalLightWorldViewProjMat[cascade] = HLSL::FrameParams->DirectionalLightViewProjMat[cascade] * HLSL::FrameParams->WorldMat;
    }
}

void ShadowMapDirectionalLightPass::Draw()
{
    if (!RenderConfig::DirectionalLight::Enabled && !RenderConfig::DirectionalLightVolume::Enabled)
        return;

    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    bool red, blue, green, alpha;
    const bool scissorEnabled = RenderContext->GetRenderStateManager()->GetScissorEnabled();
    RenderContext->GetRenderStateManager()->GetColorWriteEnabled(red, green, blue, alpha);

    RenderContext->GetRenderStateManager()->SetColorWriteEnabled(false, false, false, false);
    RenderContext->GetRenderStateManager()->SetScissorEnabled(true);

    ShadowMapDir.Enable();

    RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    assert(RenderConfig::CascadedShadowMaps::ShadowMapSize[0] == RenderConfig::CascadedShadowMaps::ShadowMapSize[1]);
    const unsigned int cascadesPerRow = (unsigned int)std::ceil(std::sqrt((float)HLSL::CSM::CascadeCount));
    const unsigned int cascadeSize = RenderConfig::CascadedShadowMaps::ShadowMapSize[0] / cascadesPerRow;
    for (unsigned int cascade = 0; cascade < HLSL::CSM::CascadeCount; cascade++)
    {
#if ENABLE_PROFILE_MARKERS
        char tmpBuf[16];
        sprintf_s(tmpBuf, "Cascade %d", cascade);
#endif
        PUSH_PROFILE_MARKER(tmpBuf);

        const glm::ivec2 size(cascadeSize, cascadeSize);
        const glm::ivec2 offset(cascadeSize * (cascade % cascadesPerRow), cascadeSize * (cascade / cascadesPerRow));
        RenderContext->SetViewport(size, offset);
        RenderContext->GetRenderStateManager()->SetScissor(size, offset);

        RenderContext->GetRenderStateManager()->SetDepthBias(RenderConfig::CascadedShadowMaps::DepthBias[cascade]);
        RenderContext->GetRenderStateManager()->SetSlopeScaledDepthBias(RenderConfig::CascadedShadowMaps::SlopeScaledDepthBias[cascade]);

        HLSL::DepthPassParams->WorldViewProjMat = HLSL::FrameParams->DirectionalLightWorldViewProjMat[cascade];

        DepthPassShader.Enable();

        // Normally, you would only render meshes whose AABB/OBB intersect with the cascade's
        // view frustum, but we don't have a big enough scene to care at the moment
        for (unsigned int mesh = 0; mesh < SponzaScene.GetModel()->arrMesh.size(); mesh++)
        {
            const unsigned int matIdx = SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx;
            const Synesthesia3D::Model::Material& material = *SponzaScene.GetModel()->arrMaterial[matIdx];
            if (material.eAlphaMode == Synesthesia3D::Model::Material::AM_BLEND)
                continue;

            PUSH_PROFILE_MARKER(material.szName.c_str());
            RenderContext->DrawVertexBuffer(SponzaScene.GetModel()->arrMesh[mesh]->pVertexBuffer);
            POP_PROFILE_MARKER();
        }

        DepthPassShader.Disable();

        ThreadSafeList<RenderResource*>::Reader tRenderResourceListReader = RenderResource::GetResourceList().GetReader();
        const vector<RenderResource*>& arrRenderResourceList = tRenderResourceListReader.GetList();
        const unsigned int pbrMaterialCount = (unsigned int)std::count_if(arrRenderResourceList.begin(), arrRenderResourceList.end(),
            [](RenderResource* const resource) { return resource->GetResourceType() == PBRMaterial::RES_PBR_MATERIAL; });

        for (unsigned int resIdx = 0, pbrMatIdx = 0; resIdx < arrRenderResourceList.size(); resIdx++)
        {
            if (arrRenderResourceList[resIdx] && arrRenderResourceList[resIdx]->GetResourceType() == PBRMaterial::RES_PBR_MATERIAL)
            {
                const PBRMaterial* const pbrMaterial = (PBRMaterial*)arrRenderResourceList[resIdx];

                PUSH_PROFILE_MARKER(pbrMaterial->GetDesc());

                HLSL::DepthPassParams->WorldViewProjMat = HLSL::FrameParams->DirectionalLightViewProjMat[cascade] * PBRMaterialTestPass::CalculateWorldMatrixForSphereIdx(pbrMatIdx++, pbrMaterialCount);

                DepthPassShader.Enable(); // Set the shader again in order to update f44WorldViewProjMat

                // It should have only one mesh, but in case we ever change that...
                for (unsigned int mesh = 0; mesh < SphereModel.GetModel()->arrMesh.size(); mesh++)
                    RenderContext->DrawVertexBuffer(SphereModel.GetModel()->arrMesh[mesh]->pVertexBuffer);

                DepthPassShader.Disable();

                POP_PROFILE_MARKER();
            }
        }

        POP_PROFILE_MARKER();
    }

    ShadowMapDir.Disable();

    RenderContext->GetRenderStateManager()->SetDepthBias(0.f);
    RenderContext->GetRenderStateManager()->SetSlopeScaledDepthBias(0.f);

    RenderContext->GetRenderStateManager()->SetColorWriteEnabled(red, green, blue, alpha);
    RenderContext->GetRenderStateManager()->SetScissorEnabled(scissorEnabled);
}

void ShadowMapDirectionalLightPass::AllocateResources()
{
    // RenderPass::AllocateResources() is called from multiple threads along with the
    // various RenderResource::Init() calls. As such, any RenderResource type that is
    // being modified here has to be locked for modification to avoid race conditions.
    //SponzaScene.LockRes();
    if (SponzaScene.WaitUntilInitialized())
        UpdateSceneAABB();
    //SponzaScene.UnlockRes();
}

void ShadowMapDirectionalLightPass::ReleaseResources()
{
}
