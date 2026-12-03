/**
 * @file        SamplerStateNVRHI.cpp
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

#include "SamplerStateNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

#include "RendererNVRHI.h"
#include "MappingsNVRHI.h"

namespace
{
    const bool AreEqual(const SamplerStateDesc& a, const SamplerStateDesc& b)
    {
        return a.nAnisotropy == b.nAnisotropy
            && a.fLodBias == b.fLodBias
            && a.eFilter == b.eFilter
            && a.vBorderColor == b.vBorderColor
            && a.eAddressingMode[0] == b.eAddressingMode[0]
            && a.eAddressingMode[1] == b.eAddressingMode[1]
            && a.eAddressingMode[2] == b.eAddressingMode[2];
            // NB: sRGB reads are handled through the shader resource view format
    }

    nvrhi::SamplerDesc ConvertSamplerDesc(const SamplerStateDesc& state)
    {
        nvrhi::SamplerDesc desc;

        switch (state.eFilter)
        {
        case SF_MIN_MAG_POINT_MIP_NONE:
        case SF_MIN_MAG_POINT_MIP_POINT:
            desc.setMinFilter(false).setMagFilter(false).setMipFilter(false);
            break;
        case SF_MIN_MAG_LINEAR_MIP_NONE:
        case SF_MIN_MAG_LINEAR_MIP_POINT:
            desc.setMinFilter(true).setMagFilter(true).setMipFilter(false);
            break;
        case SF_MIN_MAG_POINT_MIP_LINEAR:
            desc.setMinFilter(false).setMagFilter(false).setMipFilter(true);
            break;
        case SF_MIN_MAG_LINEAR_MIP_LINEAR:
            desc.setMinFilter(true).setMagFilter(true).setMipFilter(true);
            break;
        default:
            assert(false);
            break;
        }

        // Like on D3D9, anisotropic filtering overrides the min filter
        desc.setMaxAnisotropy((float)Math::Max(state.nAnisotropy, 1u));
        desc.setMipBias(state.fLodBias);
        desc.setBorderColor(nvrhi::Color(state.vBorderColor[0], state.vBorderColor[1], state.vBorderColor[2], state.vBorderColor[3]));
        desc.setAddressU(SamplerAddressingModeNVRHI(state.eAddressingMode[SamplerStateDesc::COORD_U]));
        desc.setAddressV(SamplerAddressingModeNVRHI(state.eAddressingMode[SamplerStateDesc::COORD_V]));
        desc.setAddressW(SamplerAddressingModeNVRHI(state.eAddressingMode[SamplerStateDesc::COORD_W]));

        return desc;
    }
}

SamplerStateNVRHI::SamplerStateNVRHI()
{
    for (unsigned int slot = 0; slot < MAX_NUM_PSAMPLERS; slot++)
        m_pSampler[slot] = nullptr;

    Reset();
}

SamplerStateNVRHI::~SamplerStateNVRHI()
{
}

void SamplerStateNVRHI::Reset()
{
    SamplerState::Reset();
}

const bool SamplerStateNVRHI::IsMipFilterNone(const unsigned int slot) const
{
    return m_tFlushedState[slot].eFilter == SF_MIN_MAG_POINT_MIP_NONE
        || m_tFlushedState[slot].eFilter == SF_MIN_MAG_LINEAR_MIP_NONE;
}

const bool SamplerStateNVRHI::Flush()
{
    RendererNVRHI* const renderer = RendererNVRHI::GetInstance();

    for (unsigned int slot = 0; slot < MAX_NUM_PSAMPLERS; slot++)
    {
        if (m_pSampler[slot] && AreEqual(m_tCurrentState[slot], m_tFlushedState[slot]))
        {
            m_tFlushedState[slot].bSRGBEnabled = m_tCurrentState[slot].bSRGBEnabled;
            continue;
        }

        m_tFlushedState[slot] = m_tCurrentState[slot];
        m_pSampler[slot] = renderer->GetSampler(ConvertSamplerDesc(m_tCurrentState[slot]));
        assert(m_pSampler[slot]);
    }

    return true;
}

#endif // ENABLE_NVRHI
