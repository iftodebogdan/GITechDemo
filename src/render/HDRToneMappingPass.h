#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class HDRToneMappingPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(HDRToneMappingPass)

    private:
        void LuminanceMeasurementPass();
        void LuminanceAdaptationPass();
        void ToneMappingPass();
    };
}
