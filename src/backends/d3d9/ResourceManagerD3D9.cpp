#include "stdafx.h"

#include "VertexFormatD3D9.h"
#include "IndexBufferD3D9.h"
#include "VertexBufferD3D9.h"
#include "ShaderProgramD3D9.h"
#include "TextureD3D9.h"
#include "RenderTargetD3D9.h"
#include <Synesthesia3D/Renderer.h>
#include "ResourceManagerD3D9.h"
#include "ProfilerD3D9.h"
using namespace Synesthesia3D;

const Handle<VertexFormat> ResourceManagerD3D9::CreateVertexFormat(const unsigned int attributeCount)
{
    VertexFormat* const vf = new VertexFormatD3D9(attributeCount);
    return AddVertexFormat(vf);
}

const Handle<VertexFormat> ResourceManagerD3D9::CreateVertexFormat(
    const unsigned int attributeCount, const VertexAttributeSemantic semantic,
    const VertexAttributeType type, const unsigned int semanticIdx, ...)
{
    VertexFormat* vf = new VertexFormatD3D9(attributeCount);
    unsigned int offset = 0;

    vf->SetAttribute(0, offset, semantic, type, semanticIdx);
    offset += VertexFormat::GetAttributeTypeSize(type);

    va_list args;
    va_start(args, semanticIdx);
    for (unsigned int i = 1, n = vf->GetAttributeCount(); i < n; i++)
    {
        VertexAttributeSemantic tempSemantic = va_arg(args, VertexAttributeSemantic);
        VertexAttributeType tempType = va_arg(args, VertexAttributeType);
        unsigned int tempSemanticIdx = va_arg(args, unsigned int);
        vf->SetAttribute(i, offset, tempSemantic, tempType, tempSemanticIdx);
        offset += VertexFormat::GetAttributeTypeSize(tempType);
    }
    va_end(args);

    vf->SetStride(offset);
    vf->Update();

    return AddVertexFormat(vf);
}

const Handle<IndexBuffer> ResourceManagerD3D9::CreateIndexBuffer(
    const unsigned int indexCount, const IndexBufferFormat indexFormat,
    const BufferUsage usage)
{
    IndexBuffer* ib = new IndexBufferD3D9(indexCount, indexFormat, usage);
    return AddIndexBuffer(ib);
}

const Handle<VertexBuffer> ResourceManagerD3D9::CreateVertexBuffer(
    VertexFormat* const vertexFormat, const unsigned int vertexCount,
    IndexBuffer* const indexBuffer, const BufferUsage usage)
{
    VertexBuffer* vb = new VertexBufferD3D9((VertexFormatD3D9*)vertexFormat, vertexCount, (IndexBufferD3D9*)indexBuffer, usage);
    return AddVertexBuffer(vb);
}

const Handle<ShaderProgram> ResourceManagerD3D9::CreateShaderProgram(const char* filePath, const ShaderProgramType programType, const char* entryPoint)
{
    ShaderProgramD3D9* sp = new ShaderProgramD3D9(programType);
    sp->Compile(filePath, entryPoint);
    return AddShaderProgram(sp);
}

const Handle<Texture> ResourceManagerD3D9::CreateTexture(
    const PixelFormat pixelFormat, const TextureType texType,
    const unsigned int sizeX, const unsigned int sizeY, const unsigned int sizeZ,
    const unsigned int mipCount, const BufferUsage usage)
{
    Texture* tex = new TextureD3D9(pixelFormat, texType, sizeX, sizeY, sizeZ, mipCount, usage);
    return AddTexture(tex);
}

const Handle<RenderTarget> ResourceManagerD3D9::CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat,
    const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetD3D9(targetCount, pixelFormat, width, height, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

const Handle<RenderTarget> ResourceManagerD3D9::CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat,
    const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetD3D9(targetCount, pixelFormat, widthRatio, heightRatio, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

const Handle<RenderTarget> ResourceManagerD3D9::CreateRenderTarget(const unsigned int targetCount,
    PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
    const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetD3D9(targetCount,
        pixelFormatRT0, pixelFormatRT1, pixelFormatRT2, pixelFormatRT3,
        width, height, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

const Handle<RenderTarget> ResourceManagerD3D9::CreateRenderTarget(const unsigned int targetCount,
    PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
    const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetD3D9(targetCount,
        pixelFormatRT0, pixelFormatRT1, pixelFormatRT2, pixelFormatRT3,
        widthRatio, heightRatio, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

void ResourceManagerD3D9::UnbindAll()
{
    ResourceManager::UnbindAll();

    if (RenderTargetD3D9::ms_pBBColorSurfBkp)
    {
        RenderTargetD3D9::ms_pBBColorSurfBkp->Release();
        RenderTargetD3D9::ms_pBBColorSurfBkp = nullptr;
    }

    if (RenderTargetD3D9::ms_pBBDepthSurfBkp)
    {
        RenderTargetD3D9::ms_pBBDepthSurfBkp->Release();
        RenderTargetD3D9::ms_pBBDepthSurfBkp = nullptr;
    }
}
