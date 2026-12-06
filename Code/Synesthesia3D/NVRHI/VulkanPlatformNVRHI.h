#ifndef VULKANPLATFORMNVRHI_H
#define VULKANPLATFORMNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI_VULKAN

#include <memory>
#include <vector>

#include <vulkan/vulkan.h>

namespace Synesthesia3D
{
    /**
     * @brief   The platform specific parts of the NVRHI Vulkan backend.
     *
     * @details RendererNVRHIVulkan is platform agnostic, and uses this interface for what Vulkan leaves to the platform:
     *          loading the Vulkan loader, creating a surface for the window, and the window and display properties.
     *          Each platform implements it in its own files (Windows: VulkanPlatformNVRHIWin), including Create().
     */
    class VulkanPlatformNVRHI
    {
    public:
        struct DisplayMode
        {
            unsigned int nWidth;
            unsigned int nHeight;
            unsigned int nRefreshRate;
        };

        // Creates the implementation of the current platform, for the client's window (see Renderer::Initialize())
        static std::unique_ptr<VulkanPlatformNVRHI> Create(void* windowHandle);

        // Unloads the Vulkan loader (after the instance has been destroyed)
        virtual ~VulkanPlatformNVRHI() {}

        // Makes the vendored validation layer (copied to the VulkanLayers folder next to the executable, see
        // Code/Synesthesia3D/External/VulkanValidation) known to the Vulkan loader. Called before LoadVulkanLibrary(),
        // in Debug builds. Returns false if the layer isn't there.
        virtual const bool AddValidationLayerPath() PURE_VIRTUAL;

        // Loads the Vulkan loader library (installed with the GPU driver). Returns its vkGetInstanceProcAddr, or nullptr.
        virtual PFN_vkGetInstanceProcAddr LoadVulkanLibrary() PURE_VIRTUAL;

        // The instance extension which creates surfaces for the platform's windows (besides VK_KHR_surface)
        virtual const char* const GetSurfaceExtensionName() const PURE_VIRTUAL;

        // Creates a surface for the window (the instance has the GetSurfaceExtensionName() extension enabled)
        virtual const VkResult CreateSurface(VkInstance instance, PFN_vkGetInstanceProcAddr getInstanceProcAddr, VkSurfaceKHR& surface) const PURE_VIRTUAL;

        // The size of the window's client area
        virtual void GetWindowSize(unsigned int& width, unsigned int& height) const PURE_VIRTUAL;

        // The display modes of the primary display (Vulkan doesn't enumerate the display modes of desktop monitors).
        // Returns at least one mode.
        virtual void GetDisplayModes(std::vector<DisplayMode>& modes) const PURE_VIRTUAL;
    };
}

#endif // ENABLE_NVRHI_VULKAN

#endif // VULKANPLATFORMNVRHI_H
