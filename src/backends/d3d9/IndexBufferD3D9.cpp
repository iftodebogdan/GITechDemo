#include "stdafx.h"

#include "RendererD3D9.h"
#include "MappingsD3D9.h"

#include "IndexBufferD3D9.h"
#include "ProfilerD3D9.h"
using namespace Synesthesia3D;

IndexBufferD3D9::IndexBufferD3D9(const unsigned int indexCount, const IndexBufferFormat indexFormat, const BufferUsage usage)
    : IndexBuffer(indexCount, indexFormat, usage)
    , m_pIndexBuffer(nullptr)
    , m_pTempBuffer(nullptr)
{
    if (indexCount != 0)
        Bind();
}

IndexBufferD3D9::~IndexBufferD3D9()
{
    Unbind();
}

void IndexBufferD3D9::Enable()
{
    IDirect3DDevice9* device = RendererD3D9::GetInstance()->GetDevice();
    HRESULT hr = device->SetIndices(m_pIndexBuffer);
    S3D_VALIDATE_HRESULT(hr);
}

void IndexBufferD3D9::Disable()
{
    IDirect3DDevice9* device = RendererD3D9::GetInstance()->GetDevice();
    HRESULT hr;

#ifdef _DEBUG
    IDirect3DIndexBuffer9* activeBuffer = 0;
    hr = device->GetIndices(&activeBuffer);
    S3D_VALIDATE_HRESULT(hr);
    assert(activeBuffer == m_pIndexBuffer);
    ULONG refCount = 1;
    refCount = activeBuffer->Release();
    assert(refCount == 1);
#endif

    hr = device->SetIndices(0);
    S3D_VALIDATE_HRESULT(hr);
}

void IndexBufferD3D9::Lock(const BufferLocking lockMode)
{
    assert(m_pTempBuffer == nullptr);
    HRESULT hr = m_pIndexBuffer->Lock(0, 0, &m_pTempBuffer, BufferLockingD3D9[lockMode]);
    S3D_VALIDATE_HRESULT(hr);
}

void IndexBufferD3D9::Unlock()
{
    assert(m_pTempBuffer != nullptr);
    HRESULT hr = m_pIndexBuffer->Unlock();
    S3D_VALIDATE_HRESULT(hr);
    m_pTempBuffer = nullptr;
}

void IndexBufferD3D9::Update()
{
    assert(m_pTempBuffer != nullptr);
    memcpy(m_pTempBuffer, GetData(), GetSize());
}

void IndexBufferD3D9::Bind()
{
    IDirect3DDevice9* device = RendererD3D9::GetInstance()->GetDevice();
    HRESULT hr = device->CreateIndexBuffer((UINT)m_nSize, BufferUsageD3D9[m_eBufferUsage], IndexBufferFormatD3D9[m_eIndexFormat], D3DPOOL_DEFAULT, &m_pIndexBuffer, 0);
    S3D_VALIDATE_HRESULT(hr);

    Lock(BL_WRITE_ONLY);
    Update();
    Unlock();
}

void IndexBufferD3D9::Unbind()
{
    ULONG refCount = 0;
    if(m_pIndexBuffer)
        refCount = m_pIndexBuffer->Release();
    assert(refCount == 0);
    m_pIndexBuffer = nullptr;
}