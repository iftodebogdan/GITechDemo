#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include <SynesthesiaFramework/app/App.h>

#include "GBufferPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

GBufferPass::GBufferPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

GBufferPass::~GBufferPass()
{}

void GBufferPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!RenderContext || !ResourceMgr)
        return;

    ResourceMgr->GetTexture(GBuffer.GetRenderTarget()->GetColorBuffer(0))->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(GBuffer.GetRenderTarget()->GetColorBuffer(1))->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(GBuffer.GetRenderTarget()->GetColorBuffer(2))->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(GBuffer.GetRenderTarget()->GetColorBuffer(3))->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(GBuffer.GetRenderTarget()->GetDepthBuffer())->SetAddressingMode(SAM_CLAMP);

    // Update matrices
    HLSL::FrameParams->WorldMat = makeTrans(Vec3f(0, 0, 0), Type2Type<Matrix44f>());
    HLSL::GBufferGenerationParams->WorldViewMat = HLSL::BRDFParams->ViewMat * HLSL::FrameParams->WorldMat;
    HLSL::GBufferGenerationParams->WorldViewProjMat = HLSL::FrameParams->ProjMat * HLSL::GBufferGenerationParams->WorldViewMat;
    HLSL::DepthPassAlphaTestParams->WorldViewProjMat = HLSL::FrameParams->ProjMat * HLSL::GBufferGenerationParams->WorldViewMat;
    HLSL::DepthPassParams->WorldViewProjMat = HLSL::FrameParams->ProjMat * HLSL::GBufferGenerationParams->WorldViewMat;

    // There's a good reason why the albedo buffer is sRGB. See the commented SetSRGBEnabled() call in SceneGeometryPass::Draw().
    ResourceMgr->GetTexture(GBuffer.GetRenderTarget()->GetColorBuffer(0))->SetSRGBEnabled(true);

    HLSL::DepthCopy_Source = GBuffer.GetRenderTarget()->GetDepthBuffer();
    HLSL::DownsampleParams->TexSize = Vec4f(
        (float)GBuffer.GetRenderTarget()->GetWidth(),
        (float)GBuffer.GetRenderTarget()->GetHeight(),
        1.f / (float)GBuffer.GetRenderTarget()->GetWidth(),
        1.f / (float)GBuffer.GetRenderTarget()->GetHeight()
    );
    HLSL::DownsampleParams->DepthDownsample = true;

    ResourceMgr->GetTexture(LinearFullDepthBuffer.GetRenderTarget()->GetColorBuffer())->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(LinearQuarterDepthBuffer.GetRenderTarget()->GetColorBuffer())->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(HyperbolicQuarterDepthBuffer.GetRenderTarget()->GetColorBuffer())->SetAddressingMode(SAM_CLAMP);
    ResourceMgr->GetTexture(LinearFullDepthBuffer.GetRenderTarget()->GetColorBuffer())->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(LinearQuarterDepthBuffer.GetRenderTarget()->GetColorBuffer())->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(HyperbolicQuarterDepthBuffer.GetRenderTarget()->GetColorBuffer())->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);

    RenderConfig::GBuffer::DiffuseAnisotropy = Math::clamp(RenderConfig::GBuffer::DiffuseAnisotropy, 1, (int)MAX_ANISOTROPY);
    RenderConfig::DirectionalLight::BRDFModel = gmtl::Math::clamp(RenderConfig::DirectionalLight::BRDFModel, (int)HLSL::BRDF::BlinnPhong, (int)HLSL::BRDF::BRDFModelCount - 1);
    HLSL::BRDFParams->BRDFModel = RenderConfig::DirectionalLight::BRDFModel;
}

void GBufferPass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    GBuffer.Enable();
    RenderContext->Clear(Vec4f(0.f, 0.f, 0.f, 0.f), 1.f, 0);
    DrawSubpasses();
    GBuffer.Disable();
}

void GBufferPass::AllocateResources()
{

}

void GBufferPass::ReleaseResources()
{

}
