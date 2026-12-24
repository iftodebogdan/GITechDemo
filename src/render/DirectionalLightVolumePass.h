#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class RenderTarget;

    class DirectionalLightVolumePass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(DirectionalLightVolumePass)

    protected:
        void    CalculateLightVolume();
        void    GatherSamples();
        void    ApplyLightVolume();

    private:
        RenderTarget** VolumetricLightAccumulationBuffer;
    };
}
