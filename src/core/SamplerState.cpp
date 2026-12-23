#include "stdafx.h"

#include <Synesthesia3D/SamplerState.h>
using namespace Synesthesia3D;

SamplerState::SamplerState()
{
    for (unsigned int i = 0; i < MAX_NUM_PSAMPLERS; i++)
    {
        m_tCurrentState[i].nAnisotropy = 1u;
        m_tCurrentState[i].fLodBias = 0.f;
        m_tCurrentState[i].eFilter = SF_MIN_MAG_POINT_MIP_NONE;
        m_tCurrentState[i].vBorderColor = Vec4f(0.f, 0.f, 0.f, 0.f);
        for (unsigned int j = 0; j < 3; j++)
            m_tCurrentState[i].eAddressingMode[j] = SAM_WRAP;
        m_tCurrentState[i].bSRGBEnabled = false;
    }
}

SamplerState::~SamplerState()
{}

const bool SamplerState::SetAnisotropy(const unsigned int slot, const unsigned int anisotropy)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].nAnisotropy = Math::clamp(anisotropy, 1u, (unsigned int)MAX_ANISOTROPY);
    return true;
}

const bool SamplerState::SetMipLodBias(const unsigned int slot, const float lodBias)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].fLodBias = lodBias;
    return true;
}

const bool SamplerState::SetFilter(const unsigned int slot, const SamplerFilter filter)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].eFilter = filter;
    return true;
}

const bool SamplerState::SetBorderColor(const unsigned int slot, const Vec4f& rgba)
{
    assert(
        rgba[0] >= 0.f && rgba[0] <= 1.f &&
        rgba[1] >= 0.f && rgba[1] <= 1.f &&
        rgba[2] >= 0.f && rgba[2] <= 1.f &&
        rgba[3] >= 0.f && rgba[3] <= 1.f
        );

    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].vBorderColor = rgba;
    return true;
}

const bool SamplerState::SetAddressingModeU(const unsigned int slot, const SamplerAddressingMode samU)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].eAddressingMode[0] = samU;
    return true;
}

const bool SamplerState::SetAddressingModeV(const unsigned int slot, const SamplerAddressingMode samV)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].eAddressingMode[1] = samV;
    return true;
}

const bool SamplerState::SetAddressingModeW(const unsigned int slot, const SamplerAddressingMode samW)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].eAddressingMode[2] = samW;
    return true;
}

const bool SamplerState::SetAddressingMode(const unsigned int slot, const SamplerAddressingMode samUVW)
{
    return
        SetAddressingModeU(slot, samUVW) &&
        SetAddressingModeV(slot, samUVW) &&
        SetAddressingModeW(slot, samUVW);
}

const bool SamplerState::SetSRGBEnabled(const unsigned int slot, const bool enabled)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    m_tCurrentState[slot].bSRGBEnabled = enabled;
    return true;
}

const unsigned int SamplerState::GetAnisotropy(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].nAnisotropy;
}

const float SamplerState::GetMipLodBias(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].fLodBias;
}

const SamplerFilter SamplerState::GetFilter(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].eFilter;
}

const Vec4f& SamplerState::GetBorderColor(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].vBorderColor;
}

const SamplerAddressingMode SamplerState::GetAddressingModeU(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].eAddressingMode[0];
}

const SamplerAddressingMode SamplerState::GetAddressingModeV(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].eAddressingMode[1];
}

const SamplerAddressingMode SamplerState::GetAddressingModeW(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].eAddressingMode[2];
}

const SamplerAddressingMode SamplerState::GetAddressingMode(const unsigned int slot) const
{
    return
        (GetAddressingModeU(slot) == GetAddressingModeV(slot) &&
        GetAddressingModeV(slot) == GetAddressingModeW(slot)) ?
        GetAddressingModeU(slot) : SAM_NONE;
}

const bool SamplerState::GetSRGBEnabled(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return m_tCurrentState[slot].bSRGBEnabled;
}

void SamplerState::Reset()
{
    for (unsigned int slot = 0; slot < MAX_NUM_PSAMPLERS; slot++)
    {
        SetAnisotropy(slot, 1u);
        SetMipLodBias(slot, 0.f);
        SetFilter(slot, SF_MIN_MAG_POINT_MIP_NONE);
        SetBorderColor(slot, Vec4f(0.f, 0.f, 0.f, 0.f));
        for (unsigned int j = 0; j < 3; j++)
            SetAddressingMode(slot, SAM_WRAP);
        SetSRGBEnabled(slot, false);
    }

    Flush();
}
