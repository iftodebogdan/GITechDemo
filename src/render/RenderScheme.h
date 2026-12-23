#ifndef RENDER_SCHEME_H_
#define RENDER_SCHEME_H_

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

#endif //RENDER_SCHEME_H_