#ifndef SAMPLERSTATENULL_H
#define SAMPLERSTATENULL_H

#include <Synesthesia3D/SamplerState.h>

namespace Synesthesia3D
{
    class SamplerStateNULL : public SamplerState
    {
    public:
        const bool  SetAnisotropy(const unsigned int slot, const unsigned int anisotropy);
        const bool  SetMipLodBias(const unsigned int slot, const float lodBias);
        const bool  SetFilter(const unsigned int slot, const SamplerFilter filter);
        const bool  SetBorderColor(const unsigned int slot, const Vec4f& rgba);
        const bool  SetAddressingModeU(const unsigned int slot, const SamplerAddressingMode samU);
        const bool  SetAddressingModeV(const unsigned int slot, const SamplerAddressingMode samV);
        const bool  SetAddressingModeW(const unsigned int slot, const SamplerAddressingMode samW);
        const bool  SetAddressingMode(const unsigned int slot, const SamplerAddressingMode samUVW);

        void        Reset() {}
        const bool  Flush() { return true; }

    protected:
        SamplerStateNULL() {}
        ~SamplerStateNULL() {}

        friend class RendererNULL;
    };
}

#endif // SAMPLERSTATENULL_H