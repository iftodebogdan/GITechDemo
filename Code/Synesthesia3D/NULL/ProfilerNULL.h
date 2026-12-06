#ifndef PROFILERNULL_H
#define PROFILERNULL_H

#include "Profiler.h"

namespace Synesthesia3D
{
    class ProfilerNULL : public Profiler
    {
        friend class RendererNULL;
    };
}

#endif //PROFILERNULL_H
