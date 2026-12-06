#ifndef RENDERERNVRHIVULKAN_H
#define RENDERERNVRHIVULKAN_H

#include "ResourceData.h"

#if ENABLE_NVRHI_VULKAN

#include <memory>
#include <queue>
#include <string>
#include <vector>

#include <nvrhi/vulkan.h>

#include "RendererNVRHI.h"
#include "VulkanPlatformNVRHI.h"

namespace Synesthesia3D
{
    /**
     * @brief   NVRHI Vulkan backend.
     *
     * @details Creates the Vulkan instance, device and swap chain itself (NVRHI only wraps an existing device).
     *          This class is platform agnostic: loading the Vulkan loader, creating the window's surface, and the
     *          window size and display modes go through VulkanPlatformNVRHI, which each platform implements in its
     *          own files (Windows: VulkanPlatformNVRHIWin, in the Windows project).
     *          - the Vulkan loader (installed with the GPU driver) is loaded at runtime, and the Vulkan functions used
     *            here are loaded through it (see VulkanFunctions in the implementation);
     *          - Debug builds enable the Khronos validation layer, vendored in Code/Synesthesia3D/External and copied
     *            to the VulkanLayers folder next to the executable (if it's missing, a warning is printed);
     *          - Vulkan 1.3 (timeline semaphores and dynamic rendering are required by NVRHI, scalar block layouts by the
     *            D3D constant buffer packing of the shaders), one graphics queue which also presents;
     *          - the swap chain is created with a mutable format (VK_KHR_swapchain_mutable_format) where available,
     *            so that sRGB writes can use sRGB views of the UNORM swap chain images, like on D3D11/D3D12;
     *          - borderless windowed mode only: exclusive fullscreen mode isn't supported.
     *
     *          Frame flow: WaitForBackBuffer() limits the frames in flight and acquires the next swap chain image,
     *          the frame's command list waits for the image and signals presentation (OnFrameSubmitting()), and
     *          SwapBuffers() presents. Vulkan queues must be externally synchronized: all submissions, presentation
     *          and waits for idle happen with RendererNVRHI::m_tUploadMutex locked.
     */
    class RendererNVRHIVulkan : public RendererNVRHI
    {
    protected:
        RendererNVRHIVulkan();
        virtual ~RendererNVRHIVulkan();

        // RendererNVRHI hooks
        void CheckDeviceCaps() override;
        const unsigned int QueryFormatSupport(const nvrhi::Format format) const override;
        nvrhi::IFramebuffer* const GetBackBufferFramebuffer(const bool srgb) const override;
        const Vec2i GetBackBufferSize() const override;
        const bool ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate) override;
        const bool WaitForBackBuffer() override;
        void OnFrameSubmitting() override;
        const unsigned int GetMaxFramesInFlight() const override { return MaxFramesInFlight; }
        GPUTimestampQueriesNVRHI* const GetGPUTimestampQueries() const override { return m_pTimestampQueries.get(); }

    public:
        void Initialize(void* hWnd) override;
        void SwapBuffers() override;

        const PixelFormat GetBackBufferFormat() const override;
        const char* const GetShaderTargetDefine() const override { return "NVRHI_VULKAN"; }
        const ShaderBytecodeFormat GetShaderBytecodeFormat() const override { return ShaderBytecodeFormat::SPIRV; }

    private:
        const bool LoadVulkan();
        const bool CreateInstance();
        const bool CreateSurface();
        const bool SelectPhysicalDevice();
        const bool CreateDevice();
        const bool CreateSwapChain(const unsigned int width, const unsigned int height);
        // Releases the swap chain and creates a new one, unless the window is minimized (see the implementation)
        const bool RecreateSwapChain(const unsigned int width, const unsigned int height);
        // RecreateSwapChain() at the window's size, for out-of-date swap chains (see WaitForBackBuffer())
        const bool RecreateOutOfDateSwapChain();
        void ReleaseSwapChainResources();
        void DestroySwapChain();
        void DestroyDevice();

        // The window's client area size
        const Vec2i GetWindowSize() const;

        // Maximum number of frames the CPU can be ahead of the GPU (see WaitForBackBuffer())
        static const unsigned int MaxFramesInFlight = 3;

        // The Vulkan functions used by this class (loaded at runtime, see the implementation)
        struct VulkanFunctions;
        std::unique_ptr<VulkanFunctions> m_pVk;

        // The platform specific parts (released last, after the instance, since it unloads the Vulkan loader)
        std::unique_ptr<VulkanPlatformNVRHI> m_pPlatform;

        VkInstance m_Instance = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
        VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
        VkDevice m_Device = VK_NULL_HANDLE;
        VkQueue m_GraphicsQueue = VK_NULL_HANDLE;
        uint32_t m_nGraphicsQueueFamily = ~0u;

        // Extensions enabled on the instance and device (NVRHI is told about them)
        std::vector<std::string> m_arrInstanceExtensions;
        std::vector<std::string> m_arrDeviceExtensions;
        bool m_bSwapChainMutableFormat = false;

        // The NVRHI Vulkan device. m_pDevice is the same device, wrapped by NVRHI's validation layer in Debug builds,
        // whereas the Vulkan specific interface (semaphores, see OnFrameSubmitting()) is only available on this one.
        nvrhi::vulkan::DeviceHandle m_pVulkanDevice;

        VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
        VkSwapchainKHR m_SwapChain = VK_NULL_HANDLE;
        VkFormat m_eSwapChainFormatVk = VK_FORMAT_UNDEFINED;
        nvrhi::Format m_eSwapChainFormat = nvrhi::Format::RGBA8_UNORM;
        VkExtent2D m_tSwapChainExtent = {};
        std::vector<VkImage> m_arrSwapChainImages;
        std::vector<nvrhi::FramebufferHandle> m_arrSwapChainFramebuffers; // [2 * imageIndex + srgb]
        bool m_bSwapChainOutOfDate = false;

        // Synchronization with the presentation engine: each acquired image is waited for through an acquire
        // semaphore (rotating, since the image index isn't known before acquiring), and presentation waits for the
        // present semaphore of the image (one per image)
        std::vector<VkSemaphore> m_arrAcquireSemaphores;
        std::vector<VkSemaphore> m_arrPresentSemaphores;
        unsigned int m_nAcquireSemaphoreIndex = 0;
        uint32_t m_nImageIndex = 0;
        bool m_bImageAcquired = false;

        // Frame pacing: an event query per submitted frame (see WaitForBackBuffer())
        std::queue<nvrhi::EventQueryHandle> m_FramesInFlight;
        std::vector<nvrhi::EventQueryHandle> m_FrameQueryPool;

        // GPU timestamps for the profiler (see the implementation), nullptr if the device doesn't support them
        class GPUTimestampQueriesVulkan;
        std::unique_ptr<GPUTimestampQueriesNVRHI> m_pTimestampQueries;

        friend class Renderer;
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
