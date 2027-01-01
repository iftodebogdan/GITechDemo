#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include "HDRDownsampleForBloomPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

HDRDownsampleForBloomPass::HDRDownsampleForBloomPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

HDRDownsampleForBloomPass::~HDRDownsampleForBloomPass()
{}

void HDRDownsampleForBloomPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    ResourceMgr->GetTexture(HDRDownsampleForBloomBuffer.GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);

    HLSL::DownsampleParams->DownsampleFactor = 16;
    HLSL::DownsampleParams->ApplyBrightnessFilter = false;
    HLSL::DownsampleParams->DepthDownsample = false;
}

void HDRDownsampleForBloomPass::DownsampleForBloomPass(GITechDemoApp::RenderTarget* const pSource, GITechDemoApp::RenderTarget* const pDest)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    RenderState* RenderStateManager = RenderContext->GetRenderStateManager();
    const bool blendEnabled = RenderStateManager->GetColorBlendEnabled();
    RenderStateManager->SetColorBlendEnabled(false);

    pDest->Enable();

    // Not necessary
    //RenderContext->Clear(glm::vec4(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    HLSL::DownsampleParams->TexSize = glm::vec4(
        (float)pSource->GetRenderTarget()->GetWidth(),
        (float)pSource->GetRenderTarget()->GetHeight(),
        1.f / (float)pSource->GetRenderTarget()->GetWidth(),
        1.f / (float)pSource->GetRenderTarget()->GetHeight()
        );
    HLSL::Downsample_Source = pSource->GetRenderTarget()->GetColorBuffer(0);

    DownsampleShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    DownsampleShader.Disable();

    pDest->Disable();

    RenderStateManager->SetColorBlendEnabled(blendEnabled);
}

void HDRDownsampleForBloomPass::Draw()
{
    if (!RenderConfig::PostProcessing::Bloom::Enabled)
        return;

    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    DownsampleForBloomPass(&LightAccumulationBuffer, &HDRDownsampleForBloomBuffer);
}

void HDRDownsampleForBloomPass::AllocateResources()
{

}

void HDRDownsampleForBloomPass::ReleaseResources()
{

}
