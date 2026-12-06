#include "stdafx.h"

#include "ResourceManagerNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include "VertexFormatNVRHI.h"
#include "IndexBufferNVRHI.h"
#include "VertexBufferNVRHI.h"
#include "ShaderProgramNVRHI.h"
#include "TextureNVRHI.h"
#include "RenderTargetNVRHI.h"

const unsigned int ResourceManagerNVRHI::CreateVertexFormat(const unsigned int attributeCount)
{
    VertexFormat* const vf = new VertexFormatNVRHI(attributeCount);
    return AddVertexFormat(vf);
}

const unsigned int ResourceManagerNVRHI::CreateVertexFormat(
    const unsigned int attributeCount, const VertexAttributeSemantic semantic,
    const VertexAttributeType type, const unsigned int semanticIdx, ...)
{
    VertexFormat* vf = new VertexFormatNVRHI(attributeCount);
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

const unsigned int ResourceManagerNVRHI::CreateIndexBuffer(
    const unsigned int indexCount, const IndexBufferFormat indexFormat,
    const BufferUsage usage)
{
    IndexBuffer* ib = new IndexBufferNVRHI(indexCount, indexFormat, usage);
    return AddIndexBuffer(ib);
}

const unsigned int ResourceManagerNVRHI::CreateVertexBuffer(
    VertexFormat* const vertexFormat, const unsigned int vertexCount,
    IndexBuffer* const indexBuffer, const BufferUsage usage)
{
    VertexBuffer* vb = new VertexBufferNVRHI((VertexFormatNVRHI*)vertexFormat, vertexCount, (IndexBufferNVRHI*)indexBuffer, usage);
    return AddVertexBuffer(vb);
}

const unsigned int ResourceManagerNVRHI::CreateShaderProgram(const char* filePath, const ShaderProgramType programType, const char* entryPoint)
{
    ShaderProgramNVRHI* sp = new ShaderProgramNVRHI(programType);
    sp->Compile(filePath, entryPoint);
    return AddShaderProgram(sp);
}

const unsigned int ResourceManagerNVRHI::CreateTexture(
    const PixelFormat pixelFormat, const TextureType texType,
    const unsigned int sizeX, const unsigned int sizeY, const unsigned int sizeZ,
    const unsigned int mipCount, const BufferUsage usage)
{
    Texture* tex = new TextureNVRHI(pixelFormat, texType, sizeX, sizeY, sizeZ, mipCount, usage);
    return AddTexture(tex);
}

const unsigned int ResourceManagerNVRHI::CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat,
    const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetNVRHI(targetCount, pixelFormat, width, height, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

const unsigned int ResourceManagerNVRHI::CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat,
    const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetNVRHI(targetCount, pixelFormat, widthRatio, heightRatio, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

const unsigned int ResourceManagerNVRHI::CreateRenderTarget(const unsigned int targetCount,
    PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
    const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetNVRHI(targetCount,
        pixelFormatRT0, pixelFormatRT1, pixelFormatRT2, pixelFormatRT3,
        width, height, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

const unsigned int ResourceManagerNVRHI::CreateRenderTarget(const unsigned int targetCount,
    PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
    const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat)
{
    RenderTarget* rt = new RenderTargetNVRHI(targetCount,
        pixelFormatRT0, pixelFormatRT1, pixelFormatRT2, pixelFormatRT3,
        widthRatio, heightRatio, hasMipmaps, hasDepthStencil, depthStencilFormat);
    return AddRenderTarget(rt);
}

#endif // ENABLE_NVRHI
