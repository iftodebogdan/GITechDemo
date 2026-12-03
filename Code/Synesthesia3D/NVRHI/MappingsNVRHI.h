/**
 * @file        MappingsNVRHI.h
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

#ifndef MAPPINGSNVRHI_H
#define MAPPINGSNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

namespace Synesthesia3D
{
    extern const nvrhi::Format PixelFormatNVRHI[PF_MAX];
    extern const nvrhi::TextureDimension TextureTypeNVRHI[TT_MAX];
    extern const unsigned int CubeFaceIndexNVRHI[FACE_MAX];
    extern const std::string VertexAttributeSemanticNVRHI[VAS_MAX];
    extern const nvrhi::Format VertexAttributeTypeNVRHI[VAT_MAX];
    extern const nvrhi::Format IndexBufferFormatNVRHI[IBF_MAX];

    const PixelFormat MatchPixelFormat(const nvrhi::Format fmt);
    const TextureType MatchTextureType(const nvrhi::TextureDimension dim);

    // Returns the sRGB counterpart of a UNORM format (or the format itself if there is none)
    const nvrhi::Format GetSRGBFormatNVRHI(const nvrhi::Format fmt);

    // Whether a format has an sRGB view counterpart (and thus requires a typeless resource)
    const bool HasSRGBFormatNVRHI(const nvrhi::Format fmt);

    // Render state mappings (indexed with the enum value, see RS_MAX in ResourceData.h)
    const nvrhi::BlendFactor        BlendNVRHI(const Blend blend);
    const nvrhi::BlendFactor        BlendAlphaNVRHI(const Blend blend);
    const nvrhi::ComparisonFunc     CmpNVRHI(const Cmp cmp);
    const nvrhi::StencilOp          StencilOpNVRHI(const StencilOp op);
    const nvrhi::RasterCullMode     CullNVRHI(const Cull cull);
    const nvrhi::RasterFillMode     FillNVRHI(const Fill fill);
    const nvrhi::SamplerAddressMode SamplerAddressingModeNVRHI(const SamplerAddressingMode sam);
}

#endif // ENABLE_NVRHI

#endif // MAPPINGSNVRHI_H
