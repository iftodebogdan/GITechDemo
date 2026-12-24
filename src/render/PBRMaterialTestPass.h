#pragma once

#include "FrameworkTypes.h"

namespace GITechDemoApp
{
    class PBRMaterialTestPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(PBRMaterialTestPass)

    public:
        static Matrix44f CalculateWorldMatrixForSphereIdx(const unsigned int idx, const unsigned int total);
    };
}
