#include "stdafx.h"

#include "TextureNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include <atomic>

#include "RendererNVRHI.h"
#include "MappingsNVRHI.h"

namespace
{
    std::atomic<unsigned long long> g_nTextureResourceIdCounter(0);

    // Whether the device caps list the pixel format for this texture type and usage (see RendererNVRHI::CheckDeviceCaps())
    const bool IsFormatSupported(const PixelFormat pixelFormat, const TextureType texType, const BufferUsage usage)
    {
        for (const DeviceCaps::SupportedPixelFormat& spf : Renderer::GetInstance()->GetDeviceCaps().arrSupportedPixelFormats)
            if (spf.ePixelFormat == pixelFormat && spf.eTextureType == texType && spf.eResourceUsage == usage)
                return true;
        return false;
    }
}

TextureNVRHI::TextureNVRHI(
    const PixelFormat pixelFormat, const TextureType texType,
    const unsigned int sizeX, const unsigned int sizeY, const unsigned int sizeZ,
    const unsigned int mipCount, const BufferUsage usage)
    : Texture(pixelFormat, texType, sizeX, sizeY, sizeZ, mipCount, usage)
    , m_nResourceId(0)
    , m_bMipsDirty(false)
{
    // Support for deferred initialization (loading from file)
    if (usage != BU_NONE)
        Bind();
}

TextureNVRHI::~TextureNVRHI()
{
    // Make sure the renderer doesn't keep dangling references to this texture
    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
    if (renderer)
        for (unsigned int slot = 0; slot < MAX_NUM_PSAMPLERS; slot++)
            if (renderer->GetBoundTexture(slot) == this)
                renderer->SetBoundTexture(slot, nullptr);

    Unbind();
}

void TextureNVRHI::Enable(const unsigned int texUnit) const
{
    RendererNVRHI::GetInstance()->SetBoundTexture(texUnit, this);
}

void TextureNVRHI::Disable(const unsigned int texUnit) const
{
    if (RendererNVRHI::GetInstance()->GetBoundTexture(texUnit) == this)
        RendererNVRHI::GetInstance()->SetBoundTexture(texUnit, nullptr);
}

const bool TextureNVRHI::Lock(const unsigned int mipmapLevel, const BufferLocking lockMode)
{
    if (m_eTexType == TT_CUBE)
    {
        assert(false);
        return false;
    }

    if (m_bIsLocked || m_eBufferUsage == BU_RENDERTAGET || m_eBufferUsage == BU_DEPTHSTENCIL)
        return false;

    return Texture::Lock(mipmapLevel, lockMode);
}

const bool TextureNVRHI::Lock(const CubeFace cubeFace, const unsigned int mipmapLevel, const BufferLocking lockMode)
{
    if (m_eTexType != TT_CUBE)
    {
        assert(false);
        return false;
    }

    if (m_bIsLocked || m_eBufferUsage == BU_RENDERTAGET || m_eBufferUsage == BU_DEPTHSTENCIL)
        return false;

    return Texture::Lock(cubeFace, mipmapLevel, lockMode);
}

void TextureNVRHI::Unlock()
{
    Texture::Unlock();
}

const nvrhi::Format TextureNVRHI::GetFormatNVRHI(const bool srgb) const
{
    const nvrhi::Format fmt = RendererNVRHI::GetInstance()->GetTextureFormatNVRHI(GetPixelFormat());
    return srgb ? GetSRGBFormatNVRHI(fmt) : fmt;
}

void TextureNVRHI::UploadMip(nvrhi::ICommandList* const commandList, const CubeFace face, const unsigned int mip)
{
    const s3dByte* const data = GetTextureType() == TT_CUBE ? GetMipData(face, mip) : GetMipData(mip);
    if (!data || !m_pTexture)
        return;

    const unsigned int width = GetWidth(mip);
    const unsigned int height = GetHeight(mip);
    const unsigned int depth = GetDepth(mip);
    const unsigned int arraySlice = GetTextureType() == TT_CUBE ? GetCubeFaceIndex(face) : 0u;

    size_t rowPitch = 0;
    size_t depthPitch = 0;

    if (IsCompressed())
    {
        // GetBytesPerPixel() returns the size of a block for compressed formats
        const unsigned int blocksX = Math::Max(width / 4u, 1u);
        const unsigned int blocksY = Math::Max(height / 4u, 1u);
        rowPitch = blocksX * GetBytesPerPixel(GetPixelFormat());
        depthPitch = rowPitch * blocksY;
        commandList->writeTexture(m_pTexture, arraySlice, mip, data, rowPitch, depthPitch);
    }
    else if (GetPixelFormat() == PF_R8G8B8)
    {
        // No 24 bit formats in DXGI, so expand to 32 bit
        std::vector<s3dByte> expanded(width * height * depth * 4u);
        for (unsigned int i = 0, n = width * height * depth; i < n; i++)
        {
            expanded[i * 4u + 0] = data[i * 3u + 0];
            expanded[i * 4u + 1] = data[i * 3u + 1];
            expanded[i * 4u + 2] = data[i * 3u + 2];
            expanded[i * 4u + 3] = 0xFF;
        }
        rowPitch = width * 4u;
        depthPitch = rowPitch * height;
        commandList->writeTexture(m_pTexture, arraySlice, mip, expanded.data(), rowPitch, depthPitch);
    }
    else if (RendererNVRHI::GetInstance()->IsAlphaEmulated(GetPixelFormat()))
    {
        // X8 formats stored in formats with alpha (see RendererNVRHI::IsAlphaEmulated()): the X byte becomes an alpha
        // of 1, like the alpha that D3D9/DXGI read from X8 formats
        assert(GetBytesPerPixel(GetPixelFormat()) == 4);
        std::vector<s3dByte> opaque(data, data + width * height * depth * 4u);
        for (unsigned int i = 0, n = width * height * depth; i < n; i++)
            opaque[i * 4u + 3] = 0xFF;
        rowPitch = width * 4u;
        depthPitch = rowPitch * height;
        commandList->writeTexture(m_pTexture, arraySlice, mip, opaque.data(), rowPitch, depthPitch);
    }
    else
    {
        rowPitch = width * GetBytesPerPixel(GetPixelFormat());
        depthPitch = rowPitch * height;
        commandList->writeTexture(m_pTexture, arraySlice, mip, data, rowPitch, depthPitch);
    }

    // The write leaves the texture in the CopyDest state, and setGraphicsState() only transitions the textures of a
    // binding set if it differs from the previous draw's, so request the state for sampling explicitly (in case the
    // texture was updated between two draws which use it, within the frame's command list)
    commandList->setTextureState(m_pTexture, nvrhi::TextureSubresourceSet(mip, 1, arraySlice, 1), nvrhi::ResourceStates::ShaderResource);
}

void TextureNVRHI::Update()
{
    assert(m_bIsLocked);
    if (!m_bIsLocked || !m_pTexture)
        return;

    RendererNVRHI::GetInstance()->ExecuteCommands(
        [this](nvrhi::ICommandList* commandList)
        {
            UploadMip(commandList, m_eLockedCubeFace, m_nLockedMip);
        }
    );
}

void TextureNVRHI::Bind()
{
    RendererNVRHI* const renderContext = RendererNVRHI::GetInstance();

    // Recomputes the dimensions of render targets with dynamic resolution.
    Texture::Bind();
    // NB: Texture::Bind() deletes the memory of dynamic render targets without resetting the pointer
    if (m_bIsDynamicRT)
        m_pData = nullptr;

    // Dummy color targets (depth-only render targets) do not need any memory
    if (GetPixelFormat() == PF_NONE)
        return;

    if (m_pTexture)
        return;

    // Textures loaded from files keep the pixel format stored in the file, without Texture::ValidatePixelFormat()
    // (see ResourceSerialization.cpp), so an unsupported format would only fail here. E.g. Vulkan has no X8 formats
    // (PF_X8R8G8B8), unless NVRHI_VULKAN_EMULATE_X8_FORMATS is enabled (see RendererNVRHIVulkan.h).
    if (!IsFormatSupported(GetPixelFormat(), GetTextureType(), m_eBufferUsage))
    {
        S3D_DBGPRINT("Error: pixel format %s isn't supported by %s for this texture type and usage (%s)\n",
            Renderer::GetEnumString(GetPixelFormat()), renderContext->GetAPIName(), GetSourceFile().c_str());
        assert(false);
    }

    const nvrhi::Format format = renderContext->GetTextureFormatNVRHI(GetPixelFormat());
    const nvrhi::FormatInfo& formatInfo = nvrhi::getFormatInfo(format);
    const bool isDepthStencil = formatInfo.hasDepth || formatInfo.hasStencil;
    const bool isRenderTarget = IsRenderTarget() || IsDepthStencil();

    nvrhi::ResourceStates initialState = nvrhi::ResourceStates::ShaderResource;
    if (IsRenderTarget())
        initialState = nvrhi::ResourceStates::RenderTarget;
    else if (IsDepthStencil())
        initialState = nvrhi::ResourceStates::DepthWrite;

    std::string debugName = GetSourceFile();
    if (debugName.empty())
        debugName = IsRenderTarget() ? "RenderTarget" : (IsDepthStencil() ? "DepthStencil" : "Texture");

    assert(GetTextureType() != TT_1D || (GetHeight() == 1 && GetDepth() == 1));

    nvrhi::TextureDesc textureDesc;
    textureDesc.setWidth(GetWidth())
        .setHeight(GetHeight())
        .setDepth(GetDepth())
        .setArraySize(GetTextureType() == TT_CUBE ? 6 : 1)
        .setMipLevels(GetMipCount())
        .setFormat(format)
        .setDimension(TextureTypeNVRHI[GetTextureType()])
        .setDebugName(debugName)
        .setIsRenderTarget(isRenderTarget)
        // Typeless resources allow for both linear and sRGB views (sRGB reads/writes are toggled at runtime)
        // and depth-stencil textures need to be typeless in order to be sampled
        .setIsTypeless(HasSRGBFormatNVRHI(format) || isDepthStencil)
        // The texture returns to this state at the end of every command list it's used in (it can be written to at any
        // time, see Update(), unlike the renderer's internal textures, whose state is permanent)
        .enableAutomaticStateTracking(initialState);

    if (isRenderTarget)
    {
        // The client always clears to (0, 0, 0, 0) / depth 1 / stencil 0
        textureDesc.setClearValue(isDepthStencil ? nvrhi::Color(1.f, 0.f, 0.f, 0.f) : nvrhi::Color(0.f))
            .setUseClearValue(true);
    }

    m_pTexture = renderContext->GetDevice()->createTexture(textureDesc);
    if (!m_pTexture)
    {
        // Expected if the device was removed (e.g. while loading on a worker thread): the texture stays unbound, and is
        // created again when the device is recreated (see RendererNVRHI::RecreateGPUResources())
        assert(renderContext->IsDeviceLost());
        return;
    }

    m_nResourceId = ++g_nTextureResourceIdCounter;
    m_bMipsDirty = false;
    m_arrMipGenFramebuffers.clear();
    m_arrMipGenBindingSets.clear();

    // Upload the contents of the texture
    if (!isRenderTarget && m_pData)
    {
        renderContext->ExecuteCommands(
            [this](nvrhi::ICommandList* commandList)
            {
                if (GetTextureType() == TT_CUBE)
                {
                    for (CubeFace face = FACE_XNEG; face < FACE_MAX; face = (CubeFace)(face + 1))
                        for (unsigned int mip = 0; mip < GetMipCount(); mip++)
                            UploadMip(commandList, face, mip);
                }
                else
                {
                    for (unsigned int mip = 0; mip < GetMipCount(); mip++)
                        UploadMip(commandList, FACE_NONE, mip);
                }
            }
        );
    }
}

void TextureNVRHI::Unbind()
{
    m_pTexture = nullptr;
    m_bMipsDirty = false;
    m_arrMipGenFramebuffers.clear();
    m_arrMipGenBindingSets.clear();
}

#endif // ENABLE_NVRHI
