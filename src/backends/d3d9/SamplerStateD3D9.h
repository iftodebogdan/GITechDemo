#ifndef SAMPLERSTATED3D9_H
#define SAMPLERSTATED3D9_H

#include <Synesthesia3D/SamplerState.h>

enum _D3DTEXTUREFILTERTYPE;

namespace Synesthesia3D
{
    class RendererD3D9;

    class SamplerStateD3D9 : public SamplerState
    {
    public:
        void    Reset();

    protected:
        SamplerStateD3D9();
        ~SamplerStateD3D9();

        const bool  Flush();

        _D3DTEXTUREFILTERTYPE   m_eCurrentMinFilter[MAX_NUM_PSAMPLERS];

        // Local sampler states, sync'ed with underlying API
        SamplerStateDesc m_tCurrentStateD3D9[MAX_NUM_PSAMPLERS];

        friend class RendererD3D9;
    };
}

#endif // SAMPLERSTATED3D9_H