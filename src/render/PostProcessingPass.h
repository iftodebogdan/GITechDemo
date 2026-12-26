#pragma once

#include "FrameworkTypes.h"

namespace Synesthesia3D
{
    class VertexFormat;
    class IndexBuffer;
    class VertexBuffer;
}

namespace GITechDemoApp
{
    using namespace Synesthesia3D;

    class PostProcessingPass : public RenderPass
    {
        IMPLEMENT_RENDER_PASS(PostProcessingPass)

    private:
        Handle<VertexBuffer>    m_hVertexBuffer;
        Handle<IndexBuffer>     m_hIndexBuffer;
        Handle<VertexFormat>    m_hVertexFormat;
    };
}
