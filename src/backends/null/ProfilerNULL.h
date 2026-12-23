#ifndef PROFILERNULL_H
#define PROFILERNULL_H

#include <Synesthesia3D/Profiler.h>

namespace Synesthesia3D
{
    class ProfilerNULL : public Profiler
    {
        friend class RendererNULL;
    };
}

#endif //PROFILERNULL_H
