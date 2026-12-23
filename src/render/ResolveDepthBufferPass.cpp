#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/RenderTarget.h>
#include <Synesthesia3D/Profiler.h>
using namespace Synesthesia3D;

#include "ResolveDepthBufferPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

ResolveDepthBufferPass::ResolveDepthBufferPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

ResolveDepthBufferPass::~ResolveDepthBufferPass()
{}

void ResolveDepthBufferPass::Update(float fDeltaTime)
{
    HLSL::DepthCopy_Source = GBuffer.GetRenderTarget()->GetDepthBuffer();
}

void ResolveDepthBufferPass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    PUSH_PROFILE_MARKER("Copy-resolve Depth Buffer");

    bool red, blue, green, alpha;
    const bool zWrite = RenderContext->GetRenderStateManager()->GetZWriteEnabled();
    const Cmp zFunc = RenderContext->GetRenderStateManager()->GetZFunc();
    RenderContext->GetRenderStateManager()->GetColorWriteEnabled(red, green, blue, alpha);

    RenderContext->GetRenderStateManager()->SetColorWriteEnabled(false, false, false, false);
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(true);
    RenderContext->GetRenderStateManager()->SetZFunc(CMP_ALWAYS);

    // Copy-resolve the INTZ depth buffer of the G-Buffer to the D24S8 depth buffer of
    // the light accumulation buffer for depth testing (e.g. when rendering the sky).
    DepthCopyShader.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    DepthCopyShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorWriteEnabled(red, green, blue, alpha);
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(zWrite);
    RenderContext->GetRenderStateManager()->SetZFunc(zFunc);

    POP_PROFILE_MARKER();
}

void ResolveDepthBufferPass::AllocateResources()
{

}

void ResolveDepthBufferPass::ReleaseResources()
{

}
