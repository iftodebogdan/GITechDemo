/**
 * @file        MappingsNVRHI.cpp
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

#include "stdafx.h"

#include "MappingsNVRHI.h"

#if ENABLE_NVRHI

namespace Synesthesia3D
{
    // Notes on legacy (D3D9-style) formats:
    // - D3D9's A8R8G8B8 is laid out in memory as B, G, R, A (i.e. BGRA8 in DXGI terms).
    // - Luminance formats (L8, A8L8, L16) map to their red channel equivalents. D3D9 replicates luminance
    //   into RGB when sampling, D3D12 doesn't, but the shaders only ever read the red channel of these.
    // - A8 has no NVRHI equivalent, so it is stored as R8 (it's only used for dummy textures).
    // - R8G8B8 (24 bit) has no DXGI equivalent. It is not reported as supported in the device caps,
    //   so programmatically created textures will fall back to X8R8G8B8 through Texture::ValidatePixelFormat().
    // - INTZ is a readable depth format, which maps to D24S8 (NVRHI creates it as R24G8_TYPELESS when typeless).
    const nvrhi::Format PixelFormatNVRHI[PF_MAX] =
    {
        nvrhi::Format::UNKNOWN,                 // PF_NONE
        nvrhi::Format::B5G6R5_UNORM,            // PF_R5G6B5
        nvrhi::Format::B5G5R5A1_UNORM,          // PF_A1R5G5B5
        nvrhi::Format::BGRA4_UNORM,             // PF_A4R4G4B4
        nvrhi::Format::R8_UNORM,                // PF_A8
        nvrhi::Format::R8_UNORM,                // PF_L8
        nvrhi::Format::RG8_UNORM,               // PF_A8L8
        nvrhi::Format::BGRX8_UNORM,             // PF_R8G8B8
        nvrhi::Format::BGRX8_UNORM,             // PF_X8R8G8B8
        nvrhi::Format::BGRA8_UNORM,             // PF_A8R8G8B8
        nvrhi::Format::RGBA8_UNORM,             // PF_A8B8G8R8
        nvrhi::Format::R16_UNORM,               // PF_L16
        nvrhi::Format::RG16_UNORM,              // PF_G16R16
        nvrhi::Format::RGBA16_UNORM,            // PF_A16B16G16R16
        nvrhi::Format::R16_FLOAT,               // PF_R16F
        nvrhi::Format::RG16_FLOAT,              // PF_G16R16F
        nvrhi::Format::RGBA16_FLOAT,            // PF_A16B16G16R16F
        nvrhi::Format::R32_FLOAT,               // PF_R32F
        nvrhi::Format::RG32_FLOAT,              // PF_G32R32F
        nvrhi::Format::RGBA32_FLOAT,            // PF_A32B32G32R32F
        nvrhi::Format::BC1_UNORM,               // PF_DXT1
        nvrhi::Format::BC2_UNORM,               // PF_DXT3
        nvrhi::Format::BC3_UNORM,               // PF_DXT5
        nvrhi::Format::D24S8,                   // PF_D24S8
        nvrhi::Format::D24S8,                   // PF_INTZ
    };

    const PixelFormat MatchPixelFormat(const nvrhi::Format fmt)
    {
        for (unsigned int i = 0; i < PF_MAX; i++)
        {
            if (PixelFormatNVRHI[i] == fmt)
                return (PixelFormat)i;
        }

        return PF_NONE;
    }

    // NB: 1D textures are created as 2D textures with a height of 1, because FXC's backwards compatibility mode
    // (required to compile the SM3-style shaders) converts sampler1D declarations to Texture2D resources.
    const nvrhi::TextureDimension TextureTypeNVRHI[TT_MAX] =
    {
        nvrhi::TextureDimension::Texture2D,     // TT_1D
        nvrhi::TextureDimension::Texture2D,     // TT_2D
        nvrhi::TextureDimension::Texture3D,     // TT_3D
        nvrhi::TextureDimension::TextureCube,   // TT_CUBE
    };

    const TextureType MatchTextureType(const nvrhi::TextureDimension dim)
    {
        for (unsigned int i = 0; i < TT_MAX; i++)
        {
            if (TextureTypeNVRHI[i] == dim)
                return (TextureType)i;
        }
        return TT_MAX;
    }

    // Identity mapping, same as D3D9: the texture compiler writes the faces in the
    // D3D order (+X, -X, +Y, -Y, +Z, -Z) which is also the D3D12/Vulkan array slice order.
    const unsigned int CubeFaceIndexNVRHI[FACE_MAX] =
    {
        0,  // FACE_XNEG
        1,  // FACE_YPOS
        2,  // FACE_YNEG
        3,  // FACE_ZPOS
        4,  // FACE_XPOS
        5   // FACE_ZNEG
    };

    const std::string VertexAttributeSemanticNVRHI[VAS_MAX] =
    {
        "UNKNOWN",      // VAS_NONE
        "POSITION",     // VAS_POSITION
        "NORMAL",       // VAS_NORMAL
        "TANGENT",      // VAS_TANGENT
        "BINORMAL",     // VAS_BINORMAL
        "TEXCOORD",     // VAS_TEXCOORD
        "COLOR",        // VAS_COLOR
        "BLENDINDICES", // VAS_BLENDINDICES
        "BLENDWEIGHT",  // VAS_BLENDWEIGHT
        "FOGCOORD",     // VAS_FOGCOORD
        "PSIZE",        // VAS_PSIZE
    };

    const nvrhi::Format VertexAttributeTypeNVRHI[VAT_MAX] =
    {
        nvrhi::Format::UNKNOWN,         // VAT_NONE
        nvrhi::Format::R32_FLOAT,       // VAT_FLOAT1
        nvrhi::Format::RG32_FLOAT,      // VAT_FLOAT2
        nvrhi::Format::RGB32_FLOAT,     // VAT_FLOAT3
        nvrhi::Format::RGBA32_FLOAT,    // VAT_FLOAT4
        nvrhi::Format::RG16_FLOAT,      // VAT_HALF2
        nvrhi::Format::RGBA16_FLOAT,    // VAT_HALF4
        nvrhi::Format::BGRA8_UNORM,     // VAT_UBYTE4 (D3DDECLTYPE_D3DCOLOR equivalent)
        nvrhi::Format::RG16_SINT,       // VAT_SHORT2 (NOTE: D3D9 expands these to float, which has no DXGI equivalent)
        nvrhi::Format::RGBA16_SINT      // VAT_SHORT4 (NOTE: D3D9 expands these to float, which has no DXGI equivalent)
    };

    const nvrhi::Format IndexBufferFormatNVRHI[IBF_MAX] =
    {
        nvrhi::Format::R16_UINT,        // IBF_INDEX16
        nvrhi::Format::R32_UINT,        // IBF_INDEX32
    };

    const nvrhi::Format GetSRGBFormatNVRHI(const nvrhi::Format fmt)
    {
        switch (fmt)
        {
        case nvrhi::Format::RGBA8_UNORM:
            return nvrhi::Format::SRGBA8_UNORM;
        case nvrhi::Format::BGRA8_UNORM:
            return nvrhi::Format::SBGRA8_UNORM;
        case nvrhi::Format::BGRX8_UNORM:
            return nvrhi::Format::SBGRX8_UNORM;
        case nvrhi::Format::BC1_UNORM:
            return nvrhi::Format::BC1_UNORM_SRGB;
        case nvrhi::Format::BC2_UNORM:
            return nvrhi::Format::BC2_UNORM_SRGB;
        case nvrhi::Format::BC3_UNORM:
            return nvrhi::Format::BC3_UNORM_SRGB;
        default:
            return fmt;
        }
    }

    const bool HasSRGBFormatNVRHI(const nvrhi::Format fmt)
    {
        return GetSRGBFormatNVRHI(fmt) != fmt;
    }

    const nvrhi::BlendFactor BlendNVRHI(const Blend blend)
    {
        switch (blend)
        {
        case BLEND_ZERO:                return nvrhi::BlendFactor::Zero;
        case BLEND_ONE:                 return nvrhi::BlendFactor::One;
        case BLEND_SRCCOLOR:            return nvrhi::BlendFactor::SrcColor;
        case BLEND_INVSRCCOLOR:         return nvrhi::BlendFactor::InvSrcColor;
        case BLEND_SRCALPHA:            return nvrhi::BlendFactor::SrcAlpha;
        case BLEND_INVSRCALPHA:         return nvrhi::BlendFactor::InvSrcAlpha;
        case BLEND_DESTALPHA:           return nvrhi::BlendFactor::DstAlpha;
        case BLEND_INVDESTALPHA:        return nvrhi::BlendFactor::InvDstAlpha;
        case BLEND_DESTCOLOR:           return nvrhi::BlendFactor::DstColor;
        case BLEND_INVDESTCOLOR:        return nvrhi::BlendFactor::InvDstColor;
        case BLEND_SRCALPHASAT:         return nvrhi::BlendFactor::SrcAlphaSaturate;
        case BLEND_BLENDFACTOR:         return nvrhi::BlendFactor::ConstantColor;
        case BLEND_INVBLENDFACTOR:      return nvrhi::BlendFactor::InvConstantColor;
        // BLEND_BOTHSRCALPHA and BLEND_BOTHINVSRCALPHA are resolved by the render state manager
        default:
            assert(false);
            return nvrhi::BlendFactor::One;
        }
    }

    // D3D12 does not allow color blend factors for the alpha channel,
    // so use the alpha equivalents (which is what D3D9 does implicitly).
    const nvrhi::BlendFactor BlendAlphaNVRHI(const Blend blend)
    {
        switch (blend)
        {
        case BLEND_SRCCOLOR:            return nvrhi::BlendFactor::SrcAlpha;
        case BLEND_INVSRCCOLOR:         return nvrhi::BlendFactor::InvSrcAlpha;
        case BLEND_DESTCOLOR:           return nvrhi::BlendFactor::DstAlpha;
        case BLEND_INVDESTCOLOR:        return nvrhi::BlendFactor::InvDstAlpha;
        default:                        return BlendNVRHI(blend);
        }
    }

    const nvrhi::ComparisonFunc CmpNVRHI(const Cmp cmp)
    {
        switch (cmp)
        {
        case CMP_NEVER:         return nvrhi::ComparisonFunc::Never;
        case CMP_LESS:          return nvrhi::ComparisonFunc::Less;
        case CMP_EQUAL:         return nvrhi::ComparisonFunc::Equal;
        case CMP_LESSEQUAL:     return nvrhi::ComparisonFunc::LessOrEqual;
        case CMP_GREATER:       return nvrhi::ComparisonFunc::Greater;
        case CMP_NOTEQUAL:      return nvrhi::ComparisonFunc::NotEqual;
        case CMP_GREATEREQUAL:  return nvrhi::ComparisonFunc::GreaterOrEqual;
        case CMP_ALWAYS:        return nvrhi::ComparisonFunc::Always;
        default:
            assert(false);
            return nvrhi::ComparisonFunc::Always;
        }
    }

    const nvrhi::StencilOp StencilOpNVRHI(const StencilOp op)
    {
        switch (op)
        {
        case STENCILOP_KEEP:    return nvrhi::StencilOp::Keep;
        case STENCILOP_ZERO:    return nvrhi::StencilOp::Zero;
        case STENCILOP_REPLACE: return nvrhi::StencilOp::Replace;
        case STENCILOP_INCRSAT: return nvrhi::StencilOp::IncrementAndClamp;
        case STENCILOP_DECRSAT: return nvrhi::StencilOp::DecrementAndClamp;
        case STENCILOP_INVERT:  return nvrhi::StencilOp::Invert;
        case STENCILOP_INCR:    return nvrhi::StencilOp::IncrementAndWrap;
        case STENCILOP_DECR:    return nvrhi::StencilOp::DecrementAndWrap;
        default:
            assert(false);
            return nvrhi::StencilOp::Keep;
        }
    }

    // D3D9 culls faces based on their winding (clockwise winding being front facing by default),
    // so CULL_CCW (the default) culls back faces and CULL_CW culls front faces.
    const nvrhi::RasterCullMode CullNVRHI(const Cull cull)
    {
        switch (cull)
        {
        case CULL_NONE: return nvrhi::RasterCullMode::None;
        case CULL_CW:   return nvrhi::RasterCullMode::Front;
        case CULL_CCW:  return nvrhi::RasterCullMode::Back;
        default:
            assert(false);
            return nvrhi::RasterCullMode::Back;
        }
    }

    const nvrhi::RasterFillMode FillNVRHI(const Fill fill)
    {
        switch (fill)
        {
        case FILL_POINT:        // Not supported, fall back to wireframe
            return nvrhi::RasterFillMode::Wireframe;
        case FILL_WIREFRAME:
            return nvrhi::RasterFillMode::Wireframe;
        case FILL_SOLID:
            return nvrhi::RasterFillMode::Solid;
        default:
            assert(false);
            return nvrhi::RasterFillMode::Solid;
        }
    }

    const nvrhi::SamplerAddressMode SamplerAddressingModeNVRHI(const SamplerAddressingMode sam)
    {
        switch (sam)
        {
        case SAM_CLAMP:     return nvrhi::SamplerAddressMode::Clamp;
        case SAM_WRAP:      return nvrhi::SamplerAddressMode::Wrap;
        case SAM_MIRROR:    return nvrhi::SamplerAddressMode::Mirror;
        case SAM_BORDER:    return nvrhi::SamplerAddressMode::Border;
        default:
            assert(false);
            return nvrhi::SamplerAddressMode::Wrap;
        }
    }
}

#endif // ENABLE_NVRHI
