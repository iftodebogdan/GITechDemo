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
