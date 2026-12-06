#include "stdafx.h"

#include <Renderer.h>
#include <RenderState.h>
#include <ResourceManager.h>
#include <Texture.h>
#include <RenderTarget.h>
#include <Profiler.h>
using namespace Synesthesia3D;

#include "LightingPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

LightingPass::LightingPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

LightingPass::~LightingPass()
{}

void LightingPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    ResourceMgr->GetTexture(
        LightAccumulationBuffer.GetRenderTarget()->GetColorBuffer(0)
        )->SetFilter(SF_MIN_MAG_POINT_MIP_NONE);
    ResourceMgr->GetTexture(
        LightAccumulationBuffer.GetRenderTarget()->GetColorBuffer(0)
        )->SetAddressingMode(SAM_CLAMP);
}

void LightingPass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    LightAccumulationBuffer.Enable();

    RenderContext->Clear(Vec4f(0.f, 0.f, 0.f, 0.f), 1.f, 0);

    const bool zWrite = RenderContext->GetRenderStateManager()->GetZWriteEnabled();
    const Cmp zFunc = RenderContext->GetRenderStateManager()->GetZFunc();
    const bool blendEnabled = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    const Blend DstBlend = RenderContext->GetRenderStateManager()->GetColorDstBlend();
    const Blend SrcBlend = RenderContext->GetRenderStateManager()->GetColorSrcBlend();

    // Disable Z writes, since we already have the correct depth buffer
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(false);
    RenderContext->GetRenderStateManager()->SetZFunc(CMP_ALWAYS);

    // Additive color blending is required for accumulating light
    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(true);
    RenderContext->GetRenderStateManager()->SetColorDstBlend(BLEND_ONE);
    RenderContext->GetRenderStateManager()->SetColorSrcBlend(BLEND_ONE);

    DrawChildren();

    // Reset the render states
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(zWrite);
    RenderContext->GetRenderStateManager()->SetZFunc(zFunc);
    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnabled);
    RenderContext->GetRenderStateManager()->SetColorDstBlend(DstBlend);
    RenderContext->GetRenderStateManager()->SetColorSrcBlend(SrcBlend);

    LightAccumulationBuffer.Disable();
}

void LightingPass::AllocateResources()
{

}

void LightingPass::ReleaseResources()
{

}
