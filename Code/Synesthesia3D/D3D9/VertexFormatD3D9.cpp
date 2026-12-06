#include "stdafx.h"

#include "RendererD3D9.h"
#include "MappingsD3D9.h"
#include "VertexFormatD3D9.h"
#include "ProfilerD3D9.h"
using namespace Synesthesia3D;

VertexFormatD3D9::VertexFormatD3D9(const unsigned int attributeCount)
    : VertexFormat(attributeCount)
    , m_pVertexDeclaration(nullptr)
{}

VertexFormatD3D9::~VertexFormatD3D9()
{
    Unbind();
}

void VertexFormatD3D9::Enable()
{
    IDirect3DDevice9* device = RendererD3D9::GetInstance()->GetDevice();
    
    //Sync our vertex declaration before enabling it
    if (!m_pVertexDeclaration)
        Update();

    HRESULT hr = device->SetVertexDeclaration(m_pVertexDeclaration);
    S3D_VALIDATE_HRESULT(hr);
}

void VertexFormatD3D9::Disable()
{
    //Apparently this is not needed, resulting in a warning when using the debug D3D9 libraries
    /*

    IDirect3DDevice9* device = RendererD3D9::GetInstance()->GetDevice();
    HRESULT hr;

#ifdef _DEBUG
    //Check to see if this vertex declaration is the one currently enabled
    IDirect3DVertexDeclaration9* activeDecl = nullptr;
    hr = device->GetVertexDeclaration(&activeDecl);
    S3D_VALIDATE_HRESULT(hr);
    assert(activeDecl == m_pVertexDeclaration);
    ULONG refCount = 0;
    refCount = activeDecl->Release();
    assert(refCount == 1);
#endif //_DEBUG

    hr = device->SetVertexDeclaration(0);
    S3D_VALIDATE_HRESULT(hr);
    */
}

void VertexFormatD3D9::Update()
{
    ULONG refCount = 0;
    if (m_pVertexDeclaration)
        refCount = m_pVertexDeclaration->Release();
    assert(refCount == 0);

    IDirect3DDevice9* device = RendererD3D9::GetInstance()->GetDevice();

    for (unsigned int i = 0; i < m_nAttributeCount; i++)
    {
        m_pVertexElements[i].Method = D3DDECLMETHOD_DEFAULT;
        m_pVertexElements[i].Offset = (WORD)GetOffset(i);
        m_pVertexElements[i].Stream = (WORD)0;
        m_pVertexElements[i].Type = VertexAttributeTypeD3D9[GetAttributeType(i)];
        m_pVertexElements[i].Usage = VertexAttributeSemanticD3D9[GetAttributeSemantic(i)];
        m_pVertexElements[i].UsageIndex = (BYTE)GetSemanticIndex(i);
    }

    m_pVertexElements[m_nAttributeCount].Method = 0;
    m_pVertexElements[m_nAttributeCount].Offset = 0;
    m_pVertexElements[m_nAttributeCount].Stream = 0xFF;
    m_pVertexElements[m_nAttributeCount].Type = D3DDECLTYPE_UNUSED;
    m_pVertexElements[m_nAttributeCount].Usage = 0;
    m_pVertexElements[m_nAttributeCount].UsageIndex = 0;

    HRESULT hr = device->CreateVertexDeclaration(m_pVertexElements, &m_pVertexDeclaration);
    S3D_VALIDATE_HRESULT(hr);
}

void VertexFormatD3D9::Bind()
{
    Update();
}

void VertexFormatD3D9::Unbind()
{
    ULONG refCount = 0;
    if(m_pVertexDeclaration)
        refCount = m_pVertexDeclaration->Release();
    assert(refCount == 0);
    m_pVertexDeclaration = nullptr;
}