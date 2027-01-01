#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include "SSAOPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

SSAOPass::SSAOPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
    , SSAOBuffer(SSAOFullBuffer)
    , BlurKernelCount(RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::BlurKernelCount)
{}

SSAOPass::~SSAOPass()
{}

void SSAOPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    HLSL::SSAO_NormalBuffer = GBuffer.GetRenderTarget()->GetColorBuffer(1);
    HLSL::SSAO_DepthBuffer = GBuffer.GetRenderTarget()->GetDepthBuffer();

    HLSL::SSAOParams->SampleRadius = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::SampleRadius;
    HLSL::SSAOParams->Intensity = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Intensity;
    HLSL::SSAOParams->Scale = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Scale;
    HLSL::SSAOParams->Bias = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Bias;

    if (RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::QuarterResolution)
    {
        SSAOBuffer = SSAOQuarterBuffer;
        BlurKernelCount = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::BlurKernelCount - 1;
    }
    else
    {
        SSAOBuffer = SSAOFullBuffer;
        BlurKernelCount = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::BlurKernelCount;
    }

    HLSL::ColorCopyParams->SingleChannelCopy = true;
    HLSL::ColorCopyParams->CustomColorModulator = glm::vec4(1.f, 1.f, 1.f, 1.f);
    HLSL::ColorCopyParams->ApplyTonemap = false;
}

// Generate ambient occlusion buffer
void SSAOPass::CalculateSSAO()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    PUSH_PROFILE_MARKER("Calculate");

    SSAOBuffer[0]->Enable();

    const bool blendEnable = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(false);

    // Not necesarry
    //RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    SsaoShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    SsaoShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnable);

    SSAOBuffer[0]->Disable();

    POP_PROFILE_MARKER();
}

// Blur ambient occlusion buffer
void SSAOPass::BlurSSAO()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    PUSH_PROFILE_MARKER("Blur");

    for (unsigned int i = 0; i < BlurKernelCount; i++)
    {
#if ENABLE_PROFILE_MARKERS
        char label[10];
        sprintf_s(label, "Kernel %d", RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::BlurKernel[i]);
#endif
        PUSH_PROFILE_MARKER(label);

        SSAOBuffer[(i + 1) % 2]->Enable();

        const bool blendEnable = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
        RenderContext->GetRenderStateManager()->SetColorBlendEnabled(false);

        // Not necesarry
        //RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

        ResourceMgr->GetTexture(
            SSAOBuffer[i % 2]->GetRenderTarget()->GetColorBuffer(0)
            )->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
        HLSL::Bloom_Source = SSAOBuffer[i % 2]->GetRenderTarget()->GetColorBuffer(0);
        HLSL::BloomParams->TexSize = glm::vec4(
            (float)SSAOBuffer[i % 2]->GetRenderTarget()->GetWidth(),
            (float)SSAOBuffer[i % 2]->GetRenderTarget()->GetHeight(),
            1.f / (float)SSAOBuffer[i % 2]->GetRenderTarget()->GetWidth(),
            1.f / (float)SSAOBuffer[i % 2]->GetRenderTarget()->GetHeight()
            );
        HLSL::BloomParams->Kernel = RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::BlurKernel[i];
        HLSL::BloomParams->AdjustIntensity = false;

        // Reuse the bloom shader for blurring the ambient occlusion render target
        BloomShader.Enable();
        RenderContext->DrawVertexBuffer(FullScreenTri);
        BloomShader.Disable();

        RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnable);

        SSAOBuffer[(i + 1) % 2]->Disable();

        POP_PROFILE_MARKER();
    }

    POP_PROFILE_MARKER();
}

// Apply ambient occlusion to the light accumulation buffer
void SSAOPass::ApplySSAO()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    PUSH_PROFILE_MARKER("Apply");

    //LightAccumulationBuffer.Enable();

    const bool blendEnable = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    const Blend dstBlend = RenderContext->GetRenderStateManager()->GetColorDstBlend();
    const Blend srcBlend = RenderContext->GetRenderStateManager()->GetColorSrcBlend();
    const Cmp zFunc = RenderContext->GetRenderStateManager()->GetZFunc();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(true);
    RenderContext->GetRenderStateManager()->SetColorDstBlend(BLEND_INVSRCCOLOR);
    RenderContext->GetRenderStateManager()->SetColorSrcBlend(BLEND_ZERO);
    RenderContext->GetRenderStateManager()->SetZFunc(CMP_ALWAYS);

    ResourceMgr->GetTexture(
        SSAOBuffer[BlurKernelCount % 2]->GetRenderTarget()->GetColorBuffer(0)
        )->SetFilter(SF_MIN_MAG_LINEAR_MIP_NONE);
    HLSL::ColorCopy_SourceTexture = SSAOBuffer[BlurKernelCount % 2]->GetRenderTarget()->GetColorBuffer(0);

    ColorCopyShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    ColorCopyShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnable);
    RenderContext->GetRenderStateManager()->SetColorDstBlend(dstBlend);
    RenderContext->GetRenderStateManager()->SetColorSrcBlend(srcBlend);
    RenderContext->GetRenderStateManager()->SetZFunc(zFunc);

    //LightAccumulationBuffer.Disable();

    POP_PROFILE_MARKER();
}

void SSAOPass::Draw()
{
    if (!RenderConfig::PostProcessing::ScreenSpaceAmbientOcclusion::Enabled)
        return;

    //Synesthesia3D::RenderTarget* pCurrRT = Synesthesia3D::RenderTarget::GetActiveRenderTarget();
    //if (pCurrRT)
    //  pCurrRT->Disable();

    CalculateSSAO();
    BlurSSAO();
    ApplySSAO();

    //pCurrRT->Enable();
}

void SSAOPass::AllocateResources()
{

}

void SSAOPass::ReleaseResources()
{

}
