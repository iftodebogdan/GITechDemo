#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include "FXAAPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

FXAAPass::FXAAPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

FXAAPass::~FXAAPass()
{}

void FXAAPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    ResourceMgr->GetTexture(LDRFxaaImageBuffer.GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(LDRFxaaImageBuffer.GetRenderTarget()->GetColorBuffer(0))->SetSRGBEnabled(true);

    const Synesthesia3D::RenderTarget* const srcRT = RenderConfig::PostProcessing::ToneMapping::Enabled ? LDRToneMappedImageBuffer.GetRenderTarget() : LightAccumulationBuffer.GetRenderTarget();
    HLSL::FXAAParams->TextureSize = glm::vec4(
        (float)srcRT->GetWidth(),
        (float)srcRT->GetHeight(),
        1.f / (float)srcRT->GetWidth(),
        1.f / (float)srcRT->GetHeight()
    );
    HLSL::FXAA_SourceTexture = srcRT->GetColorBuffer(0);
    ResourceMgr->GetTexture(srcRT->GetColorBuffer())->SetFilter(SF_MIN_MAG_LINEAR_MIP_NONE);
    ResourceMgr->GetTexture(srcRT->GetColorBuffer())->SetAddressingMode(SAM_CLAMP);

    HLSL::FXAA_DepthBuffer = GBuffer.GetRenderTarget()->GetDepthBuffer();
    //HLSL::FXAADepthBuffer = LinearFullDepthBuffer.GetRenderTarget()->GetColorBuffer();

    HLSL::FXAAParams->Subpix = RenderConfig::PostProcessing::FastApproximateAntiAliasing::Subpix;
    HLSL::FXAAParams->EdgeThreshold = RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeThreshold;
    HLSL::FXAAParams->EdgeThresholdMin = RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeThresholdMin;
    HLSL::FXAAParams->UseEdgeDetection = RenderConfig::PostProcessing::FastApproximateAntiAliasing::UseEdgeDetection;
    HLSL::FXAAParams->EdgeDepthThreshold = RenderConfig::PostProcessing::FastApproximateAntiAliasing::EdgeDepthThreshold;
    HLSL::FXAAParams->DebugEdgeDetection = RenderConfig::PostProcessing::FastApproximateAntiAliasing::DebugEdgeDetection;
}

void FXAAPass::Draw()
{
    if (!RenderConfig::PostProcessing::FastApproximateAntiAliasing::Enabled)
        return;

    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    LDRFxaaImageBuffer.Enable();

    const bool sRGBEnabled = RenderContext->GetRenderStateManager()->GetSRGBWriteEnabled();
    RenderContext->GetRenderStateManager()->SetSRGBWriteEnabled(true);

    // Not necesarry
    //RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    FxaaShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    FxaaShader.Disable();

    RenderContext->GetRenderStateManager()->SetSRGBWriteEnabled(sRGBEnabled);

    LDRFxaaImageBuffer.Disable();
}

void FXAAPass::AllocateResources()
{

}

void FXAAPass::ReleaseResources()
{

}
