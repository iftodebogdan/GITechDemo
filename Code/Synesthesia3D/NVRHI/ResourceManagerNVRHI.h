#ifndef RESOURCEMANAGERNVRHI_H
#define RESOURCEMANAGERNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include "ResourceManager.h"

namespace Synesthesia3D
{
    class ResourceManagerNVRHI : public ResourceManager
    {
    public:
        const unsigned int CreateVertexFormat(const unsigned int attributeCount) override;
        const unsigned int CreateVertexFormat(const unsigned int attributeCount, const VertexAttributeSemantic semantic, const VertexAttributeType type, const unsigned int semanticIdx, ...) override;
        const unsigned int CreateIndexBuffer(const unsigned int indexCount, const IndexBufferFormat indexFormat = IBF_INDEX16, const BufferUsage usage = BU_STATIC) override;
        const unsigned int CreateVertexBuffer(VertexFormat* const vertexFormat, const unsigned int vertexCount, IndexBuffer* const indexBuffer = nullptr, const BufferUsage usage = BU_STATIC) override;
        const unsigned int CreateShaderProgram(const char* filePath, const ShaderProgramType programType, const char* entryPoint = "") override;
        const unsigned int CreateTexture(const PixelFormat pixelFormat, const TextureType texType, const unsigned int sizeX, const unsigned int sizeY = 1, const unsigned int sizeZ = 1, const unsigned int mipCount = 0, const BufferUsage usage = BU_TEXTURE) override;
        const unsigned int CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat, const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) override;
        const unsigned int CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat, const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) override;
        const unsigned int CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3, const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) override;
        const unsigned int CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3, const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat) override;

    private:
        ResourceManagerNVRHI() {}
        ~ResourceManagerNVRHI() {}

        friend class RendererNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // RESOURCEMANAGERNVRHI_H
