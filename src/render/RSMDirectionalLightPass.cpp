#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include <SynesthesiaFramework/utils/Projection.h>
using namespace SynesthesiaFramework;

#include "RSMDirectionalLightPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

RSMDirectionalLightPass::RSMDirectionalLightPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

RSMDirectionalLightPass::~RSMDirectionalLightPass()
{}

void RSMDirectionalLightPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_LINEAR_MIP_NONE);
    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetColorBuffer(0))->SetAddressingMode(SAM_BORDER);
    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetColorBuffer(0))->SetBorderColor(glm::vec4(0.f, 0.f, 0.f, 0.f));
    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetColorBuffer(0))->SetSRGBEnabled(true);
    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetColorBuffer(1))->SetFilter(SF_MIN_MAG_LINEAR_MIP_NONE);
    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetDepthBuffer())->SetAddressingMode(SAM_BORDER);
    ResourceMgr->GetTexture(RSMBuffer.GetRenderTarget()->GetDepthBuffer())->SetBorderColor(glm::vec4(0.f, 0.f, 0.f, 0.f));

    // RSM matrices
    const BoundingBox& box = RenderConfig::Scene::LightSpaceAABB;
    HLSL::RSMCommonParams->RSMProjMat = glm::orthoLH_ZO(box.vMin.x, box.vMax.x, box.vMin.y, box.vMax.y, box.vMin.z, box.vMax.z);
    HLSL::RSMCaptureParams->RSMWorldViewProjMat = HLSL::RSMCommonParams->RSMProjMat * HLSL::FrameParams->LightWorldViewMat;
    HLSL::RSMCommonParams->RSMInvProjMat = glm::inverse(HLSL::RSMCommonParams->RSMProjMat);
    HLSL::RSMCommonParams->ViewToRSMViewMat = HLSL::FrameParams->DirectionalLightViewMat * HLSL::BRDFParams->InvViewMat;

    HLSL::RSMCommonParams->Intensity = RenderConfig::ReflectiveShadowMap::Intensity;
    HLSL::RSMCommonParams->KernelScale = RenderConfig::ReflectiveShadowMap::KernelScale;
    
    HLSL::RSMUpscaleParams->WeightThreshold = RenderConfig::ReflectiveShadowMap::WeightThreshold;
    HLSL::RSMUpscaleParams->DebugUpscalePass = RenderConfig::ReflectiveShadowMap::DebugUpscalePass;
}

void RSMDirectionalLightPass::Draw()
{
    if (!RenderConfig::ReflectiveShadowMap::Enabled)
        return;

    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    RSMBuffer.Enable();

    RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    for (unsigned int mesh = 0; mesh < SponzaScene.GetModel()->arrMesh.size(); mesh++)
    {
        const unsigned int matIdx = SponzaScene.GetModel()->arrMesh[mesh]->nMaterialIdx;
        if (SponzaScene.GetModel()->arrMaterial[matIdx]->eAlphaMode == Synesthesia3D::Model::Material::AM_BLEND)
            continue;

        HLSL::RSMCapture_Diffuse = SponzaScene.GetTexture(Synesthesia3D::Model::TextureDesc::TT_DIFFUSE, matIdx);

        RSMCaptureShader.Enable();
        RenderContext->DrawVertexBuffer(SponzaScene.GetModel()->arrMesh[mesh]->pVertexBuffer);
        RSMCaptureShader.Disable();
    }

    RSMBuffer.Disable();
}

void RSMDirectionalLightPass::AllocateResources()
{

}

void RSMDirectionalLightPass::ReleaseResources()
{

}
