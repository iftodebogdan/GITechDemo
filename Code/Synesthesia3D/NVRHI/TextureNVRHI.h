/**
 * @file        TextureNVRHI.h
 *
 * @note        This file is part of the "Synesthesia3D" graphics engine
 *
 * @copyright   Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * @copyright
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * @copyright
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef TEXTURENVRHI_H
#define TEXTURENVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

#include "Texture.h"
#include "MappingsNVRHI.h"

namespace Synesthesia3D
{
    class TextureNVRHI : public Texture
    {
    public:
        void Enable(const unsigned int texUnit) const override;
        void Disable(const unsigned int texUnit) const override;
        const bool Lock(const unsigned int mipmapLevel, const BufferLocking lockMode) override;
        const bool Lock(const CubeFace cubeFace, const unsigned int mipmapLevel, const BufferLocking lockMode) override;
        void Unlock() override;
        void Update() override;

        void Bind() override;
        void Unbind() override;

        const unsigned int GetCubeFaceIndex(const CubeFace cubeFace) const override { return CubeFaceIndexNVRHI[cubeFace]; }

        nvrhi::ITexture* const GetTextureNVRHI() const { return m_pTexture; }

        // Format used for shader resource views (sRGB variant if requested and available)
        const nvrhi::Format GetFormatNVRHI(const bool srgb) const;

        // Whether this render target is sized relative to the back buffer
        const bool IsDynamicRT() const { return m_bIsDynamicRT; }

        // Unique identifier of the underlying GPU resource (changes every time the resource is recreated)
        const unsigned long long GetResourceId() const { return m_nResourceId; }

        // Render targets with mips have their mip chain regenerated after being rendered to (D3D9's auto generated mipmaps)
        void SetMipsDirty() { m_bMipsDirty = m_nMipCount > 1 && IsRenderTarget(); }
        const bool AreMipsDirty() const { return m_bMipsDirty; }

    private:
        TextureNVRHI(
            const PixelFormat pixelFormat, const TextureType texType,
            const unsigned int sizeX, const unsigned int sizeY = 1, const unsigned int sizeZ = 1,
            const unsigned int mipCount = 0, const BufferUsage usage = BU_TEXTURE);
        ~TextureNVRHI();

        void UploadMip(nvrhi::ICommandList* const commandList, const CubeFace face, const unsigned int mip);

        nvrhi::TextureHandle m_pTexture;
        unsigned long long m_nResourceId;
        bool m_bMipsDirty;

        // Mip generation resources (one per destination mip)
        std::vector<nvrhi::FramebufferHandle> m_arrMipGenFramebuffers;
        std::vector<nvrhi::BindingSetHandle> m_arrMipGenBindingSets;

        friend class ResourceManagerNVRHI;
        friend class RendererNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // TEXTURENVRHI_H
