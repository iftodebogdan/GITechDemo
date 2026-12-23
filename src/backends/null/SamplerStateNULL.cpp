#include "stdafx.h"

#include "SamplerStateNULL.h"
using namespace Synesthesia3D;

const bool SamplerStateNULL::SetAnisotropy(const unsigned int slot, const unsigned int anisotropy)
{
    return SamplerState::SetAnisotropy(slot, anisotropy);
}

const bool SamplerStateNULL::SetMipLodBias(const unsigned int slot, const float lodBias)
{
    return SamplerState::SetMipLodBias(slot, lodBias);
}

const bool SamplerStateNULL::SetFilter(const unsigned int slot, const SamplerFilter filter)
{
    return SamplerState::SetFilter(slot, filter);
}

const bool SamplerStateNULL::SetBorderColor(const unsigned int slot, const Vec4f& rgba)
{
    return SamplerState::SetBorderColor(slot, rgba);
}

const bool SamplerStateNULL::SetAddressingModeU(const unsigned int slot, const SamplerAddressingMode samU)
{
    return SamplerState::SetAddressingModeU(slot, samU);
}

const bool SamplerStateNULL::SetAddressingModeV(const unsigned int slot, const SamplerAddressingMode samV)
{
    return SamplerState::SetAddressingModeV(slot, samV);
}

const bool SamplerStateNULL::SetAddressingModeW(const unsigned int slot, const SamplerAddressingMode samW)
{
    return SamplerState::SetAddressingModeW(slot, samW);
}

const bool SamplerStateNULL::SetAddressingMode(const unsigned int slot, const SamplerAddressingMode samUVW)
{
    return SamplerState::SetAddressingMode(slot, samUVW);
}
