/*=============================================================================
 * This file is part of the "GITechDemo" application
 * Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 *      File:   UIPass.h
 *      Author: Bogdan Iftode
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
=============================================================================*/

#ifndef UI_PASS_H_
#define UI_PASS_H_

#include <vector>
#include <string>

#include <gmtl/gmtl.h>

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    struct ParamCategoryWindowState
    {
        std::string categoryName;
        bool windowOpen;
    };

    // Main menu, parameter windows and texture viewer
    class UIPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(UIPass)

    private:
        void SetupUI();
        void AddParameterInWindow(ArtistParameter* const param) const;

        // UI states/parameters
        bool m_bShowAllParameters;
        bool m_bShowTextureViewer;
        float m_fAlpha;
        std::vector<ParamCategoryWindowState> m_arrParamCategoryWindowStates;

        int m_nTextureViewerIdx;
        int m_nSelectedMip;
        int m_nSelectedSlice;
        int m_nSelectedFace;
        float m_fSelectedSlice;
        gmtl::Vec<bool, 3u> m_bChannelMask;
    };
}

#endif //UI_PASS_H_
