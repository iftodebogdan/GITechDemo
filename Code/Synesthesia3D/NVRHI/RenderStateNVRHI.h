/**
 * @file        RenderStateNVRHI.h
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

#ifndef RENDERSTATENVRHI_H
#define RENDERSTATENVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <nvrhi/nvrhi.h>

#include "RenderState.h"

namespace Synesthesia3D
{
    class RenderStateNVRHI : public RenderState
    {
    public:
        const bool SetScissor(const Vec2i size, const Vec2i offset = Vec2i(0, 0));
        void Reset();

        // State as of the last Flush()
        const nvrhi::RenderState& GetRenderStateNVRHI() const { return m_tRenderStateNVRHI; }
        const unsigned long long GetRenderStateHash() const { return m_nRenderStateHash; }
        const nvrhi::Color& GetBlendConstantColor() const { return m_tBlendConstantColor; }
        const unsigned char GetStencilRef() const { return m_nStencilRef; }

        // Returns the scissor rectangle to be used with the given viewport
        const nvrhi::Rect GetScissorRect(const nvrhi::Viewport& viewport) const;

    protected:
        RenderStateNVRHI();
        ~RenderStateNVRHI();

        const bool Flush();

        nvrhi::RenderState  m_tRenderStateNVRHI;
        unsigned long long  m_nRenderStateHash;
        nvrhi::Color        m_tBlendConstantColor;
        unsigned char       m_nStencilRef;

        bool                m_bScissorRectSet;
        nvrhi::Rect         m_tScissorRect;

        friend class RendererNVRHI;
    };
}

#endif // ENABLE_NVRHI

#endif // RENDERSTATENVRHI_H
