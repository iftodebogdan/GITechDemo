/**
 * @file        SamplerStateNVRHI.h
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

#ifndef SAMPLERSTATENVRHI_H
#define SAMPLERSTATENVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

#include "SamplerState.h"

namespace Synesthesia3D
{
    class RendererNVRHI;

    class SamplerStateNVRHI : public SamplerState
    {
    public:
        void    Reset();

        // Sampler for the given slot, as of the last Flush()
        nvrhi::ISampler* const GetSamplerNVRHI(const unsigned int slot) const { return m_pSampler[slot]; }

        // D3D9's MIPFILTER_NONE has no sampler state equivalent, so it is emulated
        // by restricting the shader resource view to the first mip level
        const bool IsMipFilterNone(const unsigned int slot) const;

    protected:
        SamplerStateNVRHI();
        ~SamplerStateNVRHI();

        const bool  Flush();

        SamplerStateDesc    m_tFlushedState[MAX_NUM_PSAMPLERS];
        nvrhi::ISampler*    m_pSampler[MAX_NUM_PSAMPLERS];  // Owned by the renderer's sampler cache

        friend class RendererNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // SAMPLERSTATENVRHI_H
