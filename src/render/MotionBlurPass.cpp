#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include <SynesthesiaFramework/app/AppWindow.h>
using namespace SynesthesiaFramework;

#include "MotionBlurPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

MotionBlurPass::MotionBlurPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

MotionBlurPass::~MotionBlurPass()
{}

void MotionBlurPass::Update(const float fDeltaTime)
{
    AppWindow* const pWindow = AppWindow::GetInstance();

    HLSL::MotionBlurParams->Intensity = RenderConfig::PostProcessing::MotionBlur::Intensity;
    HLSL::MotionBlurParams->NumSamples = RenderConfig::PostProcessing::MotionBlur::NumSamples;
    HLSL::MotionBlurParams->FrameTime = Time::GetRealDeltaTime();

    HLSL::ColorCopyParams->SingleChannelCopy = false;
    HLSL::ColorCopyParams->CustomColorModulator = glm::vec4(1.f, 1.f, 1.f, 1.f);
    HLSL::ColorCopyParams->ApplyTonemap = false;
}

void MotionBlurPass::Draw()
{
    if(!RenderConfig::PostProcessing::MotionBlur::Enabled)
        return;

    if (HLSL::MotionBlurParams->FrameTime <= 0.f)
        return;

    CalculateMotionBlur();
    ApplyMotionBlur();
}

void MotionBlurPass::CalculateMotionBlur()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    PUSH_PROFILE_MARKER("Calculate");

    MotionBlurBuffer.Enable();

    const bool colorBlendEnabled = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(false);

    ResourceMgr->GetTexture(LightAccumulationBuffer.GetRenderTarget()->GetColorBuffer())->SetAddressingMode(SAM_MIRROR);
    HLSL::MotionBlur_Source = LightAccumulationBuffer.GetRenderTarget()->GetColorBuffer();
    HLSL::MotionBlur_DepthBuffer = GBuffer.GetRenderTarget()->GetDepthBuffer();

    MotionBlurShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    MotionBlurShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(colorBlendEnabled);

    MotionBlurBuffer.Disable();

    POP_PROFILE_MARKER();
}

void MotionBlurPass::ApplyMotionBlur()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    PUSH_PROFILE_MARKER("Apply");

    LightAccumulationBuffer.Enable();

    const bool blendEnabled = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    bool zWrite = RenderContext->GetRenderStateManager()->GetZWriteEnabled();
    Cmp zFunc = RenderContext->GetRenderStateManager()->GetZFunc();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(false);
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(false);
    RenderContext->GetRenderStateManager()->SetZFunc(CMP_ALWAYS);

    HLSL::ColorCopy_SourceTexture = MotionBlurBuffer.GetRenderTarget()->GetColorBuffer();

    ColorCopyShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    ColorCopyShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnabled);
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(zWrite);
    RenderContext->GetRenderStateManager()->SetZFunc(zFunc);

    LightAccumulationBuffer.Disable();

    POP_PROFILE_MARKER();
}

void MotionBlurPass::AllocateResources()
{

}

void MotionBlurPass::ReleaseResources()
{

}
