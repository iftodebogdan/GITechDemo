#ifndef RENDERERNVRHIVULKAN_H
#define RENDERERNVRHIVULKAN_H

#include "ResourceData.h"

#if ENABLE_NVRHI_VULKAN

#include <atomic>
#include <memory>
#include <queue>
#include <string>
#include <vector>

#include <nvrhi/vulkan.h>

#include "RendererNVRHI.h"
#include "VulkanPlatformNVRHI.h"

/**
 * @brief   Emulates the X8 pixel formats (PF_X8R8G8B8) on Vulkan, which has no formats without alpha.
 *
 * @details Off by default: textures with an X8 format then aren't supported on Vulkan (the device caps don't list them,
 *          and creating one from a file asserts, see TextureNVRHI::Bind()).
 *          When enabled, they're stored as BGRA8, with their alpha reading as 1 like on D3D9/DXGI:
 *          - uploads set the alpha bytes to 0xFF (TextureNVRHI::UploadMip());
 *          - render targets are cleared with an alpha of 1 (RendererNVRHI::Clear()), and pipelines don't write their
 *            alpha (RendererNVRHI::GetGraphicsPipeline());
 *          - see RendererNVRHI::GetTextureFormatNVRHI() and RendererNVRHI::IsAlphaEmulated().
 *          A render target that's rendered to without being cleared first has an undefined alpha, rather than 1.
 */
#define NVRHI_VULKAN_EMULATE_X8_FORMATS (0)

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
     *
     *          Device loss (VK_ERROR_DEVICE_LOST, e.g. after a TDR) is detected like DXGI's device removal, and the logical
     *          device is recreated by the next BeginFrame(). NVRHI's Vulkan backend throws vk::DeviceLostError from some
     *          calls on a lost device (event queries, garbage collection), so frame pacing and GPU timestamps wait on the
     *          graphics queue's timeline semaphore through the Vulkan C API instead.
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
        // Recreates the logical device, the NVRHI device, the swap chain and all GPU objects (the instance, the surface
        // and the Vulkan loader are kept)
        const bool RecreateDevice() override;

    public:
        const bool IsDeviceLost() const override;
        void Initialize(void* hWnd) override;
        void SwapBuffers() override;

        const PixelFormat GetBackBufferFormat() const override;
#if NVRHI_VULKAN_EMULATE_X8_FORMATS
        const nvrhi::Format GetTextureFormatNVRHI(const PixelFormat pixelFormat) const override;
        const bool IsAlphaEmulated(const PixelFormat pixelFormat) const override;
#endif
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
        // Destroys the logical device (and the NVRHI device), but keeps the instance and the surface
        void DestroyLogicalDevice();
        // Destroys the logical device, the surface and the instance, and unloads the Vulkan loader
        void DestroyDevice();

        // Device loss: records a VK_ERROR_DEVICE_LOST result of the given call (the device is recreated by the next
        // BeginFrame(), see RecreateDevice())
        void OnDeviceLost(const char* const call);
        // Whether the GPU has finished the given NVRHI submission (true on a lost device, or if there's no device)
        const bool IsSubmissionComplete(const unsigned long long submissionID) const;
        // Waits until the GPU has finished the given NVRHI submission. Returns false if the device is lost.
        const bool WaitForSubmission(const unsigned long long submissionID);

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
        bool m_bSwapChainVSync = false; // The vsync setting the swap chain's present mode was chosen for

        // Synchronization with the presentation engine: each acquired image is waited for through an acquire
        // semaphore (rotating, since the image index isn't known before acquiring), and presentation waits for the
        // present semaphore of the image (one per image)
        std::vector<VkSemaphore> m_arrAcquireSemaphores;
        std::vector<VkSemaphore> m_arrPresentSemaphores;
        unsigned int m_nAcquireSemaphoreIndex = 0;
        uint32_t m_nImageIndex = 0;
        bool m_bImageAcquired = false;

        // Frame pacing: the NVRHI submission ID of each frame in flight (see WaitForBackBuffer())
        std::queue<unsigned long long> m_FramesInFlight;

        // Device loss (see IsDeviceLost()). m_bDeviceLost is set when a Vulkan call reports VK_ERROR_DEVICE_LOST (it can
        // be read from any thread, see GetMessageCallback()), m_bDeviceRecreationPending until recreation succeeds.
        std::atomic<bool> m_bDeviceLost = { false };
        bool m_bDeviceRecreationPending = false;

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
