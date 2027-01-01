#include "stdafx.h"

#include <Synesthesia3D/Renderer.h>
#include <Synesthesia3D/ResourceManager.h>
#include <Synesthesia3D/IndexBuffer.h>
#include <Synesthesia3D/VertexFormat.h>
#include <Synesthesia3D/VertexBuffer.h>
using namespace Synesthesia3D;

#include "AppResources.h"
#include "PostProcessingPass.h"
using namespace GITechDemoApp;

PostProcessingPass::PostProcessingPass(const char* const passName, RenderPass* const parentPass)
    : RenderPass(passName, parentPass)
{

}

PostProcessingPass::~PostProcessingPass()
{

}

void PostProcessingPass::Update(const float fDeltaTime)
{

}

void PostProcessingPass::Draw()
{
    if (RenderConfig::PostProcessing::Enabled)
        DrawSubpasses();
}

void PostProcessingPass::AllocateResources()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (!RenderContext)
        return;

    ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
    if (!ResourceMgr)
        return;

    // Create a full screen quad (it's actually an over-sized triangle) for fullscreen effects and processing
    m_hVertexFormat = ResourceMgr->CreateVertexFormat(1, VAS_POSITION, VAT_FLOAT4, 0);
    VertexFormat* vf = ResourceMgr->GetVertexFormat(m_hVertexFormat);

    m_hIndexBuffer = ResourceMgr->CreateIndexBuffer(3);
    IndexBuffer* ib = ResourceMgr->GetIndexBuffer(m_hIndexBuffer);
    const unsigned short fsqIndices[] = { 0, 1, 2 };
    ib->Lock(BL_WRITE_ONLY);
    ib->SetIndices(fsqIndices, 3);
    ib->Update();
    ib->Unlock();

    m_hVertexBuffer = ResourceMgr->CreateVertexBuffer(vf, 3, ib);
    FullScreenTri = ResourceMgr->GetVertexBuffer(m_hVertexBuffer);

    FullScreenTri->Lock(BL_WRITE_ONLY);
    FullScreenTri->Position<glm::vec4>(0) = glm::vec4(-1.f, 1.f, 1.f, 1.f);
    FullScreenTri->Position<glm::vec4>(1) = glm::vec4(3.f, 1.f, 1.f, 1.f);
    FullScreenTri->Position<glm::vec4>(2) = glm::vec4(-1.f, -3.f, 1.f, 1.f);
    FullScreenTri->Update();
    FullScreenTri->Unlock();
}

void PostProcessingPass::ReleaseResources()
{
    Renderer* RenderContext = Renderer::GetInstance();
    if (RenderContext)
    {
        ResourceManager* ResourceMgr = RenderContext->GetResourceManager();
        if (ResourceMgr)
        {
            ResourceMgr->ReleaseVertexBuffer(m_hVertexBuffer);
            ResourceMgr->ReleaseIndexBuffer(m_hIndexBuffer);
            ResourceMgr->ReleaseVertexFormat(m_hVertexFormat);
        }
    }

    m_hVertexBuffer = NullHandle;
    m_hIndexBuffer = NullHandle;
    m_hVertexFormat = NullHandle;
    FullScreenTri = nullptr;
}
