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
