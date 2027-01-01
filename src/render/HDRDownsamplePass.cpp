#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include "HDRDownsamplePass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

HDRDownsamplePass::HDRDownsamplePass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

HDRDownsamplePass::~HDRDownsamplePass()
{}

void HDRDownsamplePass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    ResourceMgr->GetTexture(HDRDownsampleBuffer[QUARTER]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(HDRDownsampleBuffer[SIXTEENTH]->GetRenderTarget()->GetColorBuffer(0))->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);

    HLSL::DownsampleParams->DownsampleFactor = 4;
    HLSL::DownsampleParams->ApplyBrightnessFilter = false;
    HLSL::DownsampleParams->DepthDownsample = false;
}

void HDRDownsamplePass::DownsamplePass(GITechDemoApp::RenderTarget* const pSource, GITechDemoApp::RenderTarget* const pDest)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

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
}

void HDRDownsamplePass::Draw()
{
    if (!RenderConfig::PostProcessing::ToneMapping::Enabled)
        return;

    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    DownsamplePass(&LightAccumulationBuffer, HDRDownsampleBuffer[QUARTER]);
    DownsamplePass(HDRDownsampleBuffer[QUARTER], HDRDownsampleBuffer[SIXTEENTH]);
}

void HDRDownsamplePass::AllocateResources()
{

}

void HDRDownsamplePass::ReleaseResources()
{

}
