#ifndef RESOURCEMANAGERNULL_H
#define RESOURCEMANAGERNULL_H

#include <Synesthesia3D/ResourceManager.h>

namespace Synesthesia3D
{
    class ResourceManagerNULL : public ResourceManager
    {
    public:
        const unsigned int CreateVertexFormat(const unsigned int attributeCount);
        const unsigned int CreateVertexFormat(
            const unsigned int attributeCount, const VertexAttributeSemantic semantic,
            const VertexAttributeType type, const unsigned int semanticIdx, ...);

        const unsigned int CreateIndexBuffer(
            const unsigned int indexCount, const IndexBufferFormat indexFormat = IBF_INDEX16,
            const BufferUsage usage = BU_STATIC);

        const unsigned int CreateVertexBuffer(
            VertexFormat* const vertexFormat, const unsigned int vertexCount,
            IndexBuffer* const indexBuffer = nullptr, const BufferUsage usage = BU_STATIC);

        const unsigned int CreateShaderProgram(const char* filePath, const ShaderProgramType programType, const char* entryPoint = "");

        const unsigned int CreateTexture(
            const PixelFormat pixelFormat, const TextureType texType,
            const unsigned int sizeX, const unsigned int sizeY = 1, const unsigned int sizeZ = 1,
            const unsigned int mipCount = 0, const BufferUsage usage = BU_TEXTURE);

        const unsigned int CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat,
            const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        const unsigned int CreateRenderTarget(const unsigned int targetCount, PixelFormat pixelFormat,
            const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        const unsigned int CreateRenderTarget(const unsigned int targetCount,
            PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
            const unsigned int width, const unsigned int height, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);
        const unsigned int CreateRenderTarget(const unsigned int targetCount,
            PixelFormat pixelFormatRT0, PixelFormat pixelFormatRT1, PixelFormat pixelFormatRT2, PixelFormat pixelFormatRT3,
            const float widthRatio, const float heightRatio, bool hasMipmaps, bool hasDepthStencil, PixelFormat depthStencilFormat);

    private:
        ResourceManagerNULL() {}
        ~ResourceManagerNULL() {}

        friend class RendererNULL;
    };
}

#endif // RESOURCEMANAGERNULL_H