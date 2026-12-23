#ifndef ASCII_PASS_H_
#define ASCII_PASS_H_

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class RenderTarget;
}

namespace GITechDemoApp
{
    class ASCIIPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(ASCIIPass)

    private:
        void CopySourceImageAndGenerateMips();
        void ApplyASCIIEffect();

        Synesthesia3D::RenderTarget* m_pSourceImageMipChain;
        unsigned int m_nSourceImageMipChainIdx;
    };
}

#endif // ASCII_PASS_H_
