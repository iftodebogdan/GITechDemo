#ifndef RENDERSTATENULL_H
#define RENDERSTATENULL_H

#include <Synesthesia3D/RenderState.h>

namespace Synesthesia3D
{
    class RenderStateNULL : public RenderState
    {
    protected:
        RenderStateNULL() {}
        ~RenderStateNULL() {}

        const bool  SetScissor(const Vec2i /*size*/, const Vec2i /*offset = Vec2i(0, 0)*/) { return true; }
        const bool  Flush() { return true; }

        friend class RendererNULL;
    };
}

#endif // RENDERSTATENULL_H