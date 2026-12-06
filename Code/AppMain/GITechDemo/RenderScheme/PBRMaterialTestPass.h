#ifndef PBR_MATERIAL_TEST_PASS_H_
#define PBR_MATERIAL_TEST_PASS_H_

#include "RenderPass.h"
#include "RenderResource.h"

namespace GITechDemoApp
{
    class PBRMaterialTestPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(PBRMaterialTestPass)

    public:
        static Matrix44f CalculateWorldMatrixForSphereIdx(const unsigned int idx, const unsigned int total);
    };
}

#endif // PBR_MATERIAL_TEST_PASS_H_
