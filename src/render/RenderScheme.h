#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class RenderScheme
    {
    public:
        static RenderPass&  GetRootPass() { return RootPass; }
        static void         Draw() { RootPass.Draw(); }

        static void         AllocateResources() { RootPass.AllocateResources(); }
        static void         ReleaseResources() { RootPass.ReleaseResources(); }

    private:
        static RenderPass   RootPass;
    };
}
