#ifndef RENDERERNVRHIVULKAN_H
#define RENDERERNVRHIVULKAN_H

#include "ResourceData.h"

#if ENABLE_NVRHI_VULKAN

#include "RendererNVRHI.h"

namespace Synesthesia3D
{
    class RendererNVRHIVulkan : public RendererNVRHI
    {

    };
}

#else // ENABLE_NVRHI_VULKAN

#include "RendererNULL.h"

namespace Synesthesia3D
{
    typedef RendererNULL RendererNVRHIVulkan;
}

#endif // ENABLE_NVRHI_VULKAN

#endif // RENDERERNVRHIVULKAN_H
