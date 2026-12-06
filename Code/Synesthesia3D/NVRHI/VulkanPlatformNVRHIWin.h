#ifndef VULKANPLATFORMNVRHIWIN_H
#define VULKANPLATFORMNVRHIWIN_H

#include "ResourceData.h"

#if ENABLE_NVRHI_VULKAN

#include "VulkanPlatformNVRHI.h"

namespace Synesthesia3D
{
    // Windows implementation of the Vulkan backend's platform specific parts (Win32 surface, vulkan-1.dll)
    class VulkanPlatformNVRHIWin : public VulkanPlatformNVRHI
    {
    public:
        explicit VulkanPlatformNVRHIWin(const HWND hWnd);
        ~VulkanPlatformNVRHIWin();

        const bool AddValidationLayerPath() override;
        PFN_vkGetInstanceProcAddr LoadVulkanLibrary() override;
        const char* const GetSurfaceExtensionName() const override;
        const VkResult CreateSurface(VkInstance instance, PFN_vkGetInstanceProcAddr getInstanceProcAddr, VkSurfaceKHR& surface) const override;
        void GetWindowSize(unsigned int& width, unsigned int& height) const override;
        void GetDisplayModes(std::vector<DisplayMode>& modes) const override;

    private:
        HWND m_hWnd = nullptr;
        HMODULE m_hVulkanLibrary = nullptr;
    };
}

#endif // ENABLE_NVRHI_VULKAN

#endif // VULKANPLATFORMNVRHIWIN_H
