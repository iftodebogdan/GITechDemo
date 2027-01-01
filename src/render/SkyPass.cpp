#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/RenderState.h>
#include <Synesthesia3D/Texture.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/IndexBuffer.h>
#include <Synesthesia3D/VertexBuffer.h>
#include <Synesthesia3D/VertexFormat.h>
#include <Synesthesia3D/RenderTarget.h>
using namespace Synesthesia3D;

#include <SynesthesiaFramework/utils/Projection.h>
using namespace SynesthesiaFramework;

#include "GITechDemo.h"

#include "SkyPass.h"
using namespace GITechDemoApp;

#include "AppResources.h"

SkyPass::SkyPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{}

SkyPass::~SkyPass()
{}

void SkyPass::AllocateResources()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    // Create a cube VB for sky
    // The cube is aligned with world axes so that the camera can rotate freely,
    // giving the impression that the sky is stationary. Also, the center of the
    // cube is positioned at the camera's location so as not to break the illusion
    // that the sky "hemisphere" is actually a giant cube.
    // NB: in the pixel shader responsible for drawing the sky, the visible face(s)
    // are pushed back to the maximum depth (far plane) so as not to be drawn
    // over objects that are not inside the cube (bigger depth).
    m_hVertexFormat = ResourceMgr->CreateVertexFormat(1, VAS_POSITION, VAT_FLOAT4, 0);
    VertexFormat* vf = ResourceMgr->GetVertexFormat(m_hVertexFormat);

    m_hIndexBuffer = ResourceMgr->CreateIndexBuffer(36);
    IndexBuffer* ib = ResourceMgr->GetIndexBuffer(m_hIndexBuffer);
    const unsigned short sbIndices[] = {
        0, 1, 2, 2, 1, 3,   // front
        5, 4, 7, 7, 4, 6,   // back
        4, 0, 6, 6, 0, 2,   // left
        1, 5, 3, 3, 5, 7,   // right
        4, 5, 0, 0, 5, 1,   // top
        2, 3, 6, 6, 3, 7    // bottom
    };
    ib->Lock(BL_WRITE_ONLY);
    ib->SetIndices(sbIndices, 36);
    ib->Update();
    ib->Unlock();

    m_hSkyBoxCube = ResourceMgr->CreateVertexBuffer(vf, 8, ib);
    m_pSkyBoxCube = ResourceMgr->GetVertexBuffer(m_hSkyBoxCube);

    m_pSkyBoxCube->Lock(BL_WRITE_ONLY);
    m_pSkyBoxCube->Position<glm::vec4>(0) = glm::vec4(-1.f, 1.f, 1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(1) = glm::vec4(1.f, 1.f, 1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(2) = glm::vec4(-1.f, -1.f, 1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(3) = glm::vec4(1.f, -1.f, 1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(4) = glm::vec4(-1.f, 1.f, -1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(5) = glm::vec4(1.f, 1.f, -1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(6) = glm::vec4(-1.f, -1.f, -1.f, 1.f);
    m_pSkyBoxCube->Position<glm::vec4>(7) = glm::vec4(1.f, -1.f, -1.f, 1.f);
    m_pSkyBoxCube->Update();
    m_pSkyBoxCube->Unlock();
}

void SkyPass::ReleaseResources()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (RenderContext)
    {
        ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
        if (ResourceMgr)
        {
            ResourceMgr->ReleaseVertexBuffer(m_hSkyBoxCube);
            ResourceMgr->ReleaseIndexBuffer(m_hIndexBuffer);
            ResourceMgr->ReleaseVertexFormat(m_hVertexFormat);
        }
    }

    m_hSkyBoxCube = NullHandle;
    m_hIndexBuffer = NullHandle;
    m_hVertexFormat = NullHandle;
    m_pSkyBoxCube = nullptr;
}

void SkyPass::Update(const float fDeltaTime)
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    // Don't use the infinite projection matrix so as not to cause artifacts due to the sky
    // being placed at depth 1, which is a singularity for the respective projection equation.
    if (RenderConfig::Camera::InfiniteProjection)
    {
        HLSL::SkyboxParams->SkyViewProjMat = glm::perspectiveLH_ZO(
            glm::radians(RenderConfig::Camera::FoV),
            (float)GBuffer.GetRenderTarget()->GetWidth() / (float)GBuffer.GetRenderTarget()->GetHeight(),
            RenderConfig::Camera::ZNear,
            RenderConfig::Camera::ZFar);
    }
    else
    {
        HLSL::SkyboxParams->SkyViewProjMat = HLSL::FrameParams->ProjMat;
    }

    const glm::mat4 viewRotMat(glm::mat3(HLSL::BRDFParams->ViewMat)); // Remove translation from view matrix

    HLSL::SkyboxParams->SkyViewProjMat = HLSL::SkyboxParams->SkyViewProjMat * viewRotMat; // Final sky projection matrix

    SkyTexture.GetTexture()->SetFilter(SF_MIN_MAG_LINEAR_MIP_LINEAR);
    SkyTexture.GetTexture()->SetSRGBEnabled(true);

    HLSL::Skybox_SkyCube = SkyTexture.GetHandle();

    HLSL::SkyboxParams->SunRadius = RenderConfig::SkyBox::SunRadius;
    HLSL::SkyboxParams->SunBrightness = RenderConfig::SkyBox::SunBrightness;
}

// Draw a world axis-aligned cube with its' center coinciding with the camera's position.
// The vertex shader sets the visible face(s) at max depth so as to not draw over
// other objects that aren't inside the cube (which, at 2x2x2, is quite small)
void SkyPass::Draw()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    const bool blendEnabled = RenderContext->GetRenderStateManager()->GetColorBlendEnabled();
    const Blend DstBlend = RenderContext->GetRenderStateManager()->GetColorDstBlend();
    const Blend SrcBlend = RenderContext->GetRenderStateManager()->GetColorSrcBlend();
    const bool zWriteEnable = RenderContext->GetRenderStateManager()->GetZWriteEnabled();
    const Cmp zFunc = RenderContext->GetRenderStateManager()->GetZFunc();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(true);
    RenderContext->GetRenderStateManager()->SetColorDstBlend(BLEND_ZERO);
    RenderContext->GetRenderStateManager()->SetColorSrcBlend(BLEND_ONE);
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(false);
    RenderContext->GetRenderStateManager()->SetZFunc(CMP_LESSEQUAL);

    SkyBoxShader.Enable();
    RenderContext->DrawVertexBuffer(m_pSkyBoxCube);
    SkyBoxShader.Disable();

    RenderContext->GetRenderStateManager()->SetColorBlendEnabled(blendEnabled);
    RenderContext->GetRenderStateManager()->SetColorDstBlend(DstBlend);
    RenderContext->GetRenderStateManager()->SetColorSrcBlend(SrcBlend);
    RenderContext->GetRenderStateManager()->SetZWriteEnabled(zWriteEnable);
    RenderContext->GetRenderStateManager()->SetZFunc(zFunc);
}