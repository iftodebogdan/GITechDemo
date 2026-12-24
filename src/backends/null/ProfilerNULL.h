#pragma once

#include <Synesthesia3D/Profiler.h>

namespace Synesthesia3D
{
    class ProfilerNULL : public Profiler
    {
        friend class RendererNULL;
    };
}
