#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include "DepthDownsamplePass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

DepthDownsamplePass::DepthDownsamplePass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

DepthDownsamplePass::~DepthDownsamplePass()
{}

void DepthDownsamplePass::Update(const float fDeltaTime)
{
    HLSL::DownsampleParams->DepthDownsample = true;
    HLSL::Downsample_Source = GBuffer.GetRenderTarget()->GetDepthBuffer();
}

void DepthDownsamplePass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    // Generate linear depth buffer and quarter-resolution versions of the hyperbolic and linear depth buffers
    const bool blendEnable = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(false);

    HLSL::DownsampleParams->ReconstructDepth = false;
    HLSL::DownsampleParams->DownsampleFactor = 4;
    DownsampleShader.Enable();
    HyperbolicQuarterDepthBuffer.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    HyperbolicQuarterDepthBuffer.Disable();
    DownsampleShader.Disable();

    HLSL::DownsampleParams->ReconstructDepth = true;
    HLSL::DownsampleParams->DownsampleFactor = 1;
    DownsampleShader.Enable();
    LinearFullDepthBuffer.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    LinearFullDepthBuffer.Disable();
    DownsampleShader.Disable();

    HLSL::DownsampleParams->ReconstructDepth = true;
    HLSL::DownsampleParams->DownsampleFactor = 4;
    DownsampleShader.Enable();
    LinearQuarterDepthBuffer.Enable();
    RenderContext->DrawVertexBuffer(FullScreenTri);
    LinearQuarterDepthBuffer.Disable();
    DownsampleShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnable);
}

void DepthDownsamplePass::AllocateResources()
{

}

void DepthDownsamplePass::ReleaseResources()
{

}
