#include "stdafx.h"

// The Vulkan loader is loaded at runtime (see LoadVulkan()), so the functions are called through pointers
#define VK_NO_PROTOTYPES

#include "RendererNVRHIVulkan.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI_VULKAN

#include <algorithm>

#include <nvrhi/validation.h>

#include "MappingsNVRHI.h"

// The Vulkan functions used by RendererNVRHIVulkan, by the object they're loaded from
#define S3D_VK_GLOBAL_FUNCTIONS(X) \
    X(vkCreateInstance) \
    X(vkEnumerateInstanceExtensionProperties) \
    X(vkEnumerateInstanceLayerProperties)

#define S3D_VK_INSTANCE_FUNCTIONS(X) \
    X(vkDestroyInstance) \
    X(vkCreateDebugUtilsMessengerEXT) \
    X(vkDestroyDebugUtilsMessengerEXT) \
    X(vkEnumeratePhysicalDevices) \
    X(vkGetPhysicalDeviceProperties) \
    X(vkGetPhysicalDeviceFeatures) \
    X(vkGetPhysicalDeviceFeatures2) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) \
    X(vkGetPhysicalDeviceFormatProperties) \
    X(vkGetPhysicalDeviceImageFormatProperties) \
    X(vkEnumerateDeviceExtensionProperties) \
    X(vkDestroySurfaceKHR) \
    X(vkGetPhysicalDeviceSurfaceSupportKHR) \
    X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR) \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR) \
    X(vkCreateDevice) \
    X(vkGetDeviceProcAddr)

#define S3D_VK_DEVICE_FUNCTIONS(X) \
    X(vkDestroyDevice) \
    X(vkGetDeviceQueue) \
    X(vkCreateSemaphore) \
    X(vkDestroySemaphore) \
    X(vkCreateSwapchainKHR) \
    X(vkDestroySwapchainKHR) \
    X(vkGetSwapchainImagesKHR) \
    X(vkAcquireNextImageKHR) \
    X(vkQueuePresentKHR) \
    X(vkCreateQueryPool) \
    X(vkDestroyQueryPool) \
    X(vkCmdResetQueryPool) \
    X(vkCmdWriteTimestamp) \
    X(vkGetQueryPoolResults) \
    X(vkGetSemaphoreCounterValue) \
    X(vkWaitSemaphores)

struct RendererNVRHIVulkan::VulkanFunctions
{
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;

#define S3D_VK_DECLARE_FUNCTION(name) PFN_##name name = nullptr;
    S3D_VK_GLOBAL_FUNCTIONS(S3D_VK_DECLARE_FUNCTION)
    S3D_VK_INSTANCE_FUNCTIONS(S3D_VK_DECLARE_FUNCTION)
    S3D_VK_DEVICE_FUNCTIONS(S3D_VK_DECLARE_FUNCTION)
#undef S3D_VK_DECLARE_FUNCTION
};

namespace
{
    const char* const ValidationLayerName = "VK_LAYER_KHRONOS_validation";

    // Validation messages which aren't reported (like the D3D12 debug layer's deny list, see RendererNVRHID3D12)
    const char* const IgnoredMessageIds[] =
    {
        // Depth-only passes use pixel shaders which output colour, without a colour attachment (the D3D9 dummy colour
        // buffer pattern, see Base/RenderTarget.cpp). D3D12: CREATEGRAPHICSPIPELINESTATE_RENDERTARGETVIEW_NOT_SET.
        "Undefined-Value-ShaderOutputNotConsumed-DynamicRendering",
    };

    const bool HasExtension(const std::vector<VkExtensionProperties>& extensions, const char* const name)
    {
        return std::any_of(extensions.begin(), extensions.end(),
            [name](const VkExtensionProperties& ext) { return strcmp(ext.extensionName, name) == 0; });
    }

    // Validation layer and driver messages, printed like the D3D debug layer's (validation errors assert)
    VKAPI_ATTR VkBool32 VKAPI_CALL DebugMessengerCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
        VkDebugUtilsMessageTypeFlagsEXT types, const VkDebugUtilsMessengerCallbackDataEXT* data, void* userData)
    {
        (void)types;

        const char* const idName = data && data->pMessageIdName ? data->pMessageIdName : "";
        for (const char* const ignored : IgnoredMessageIds)
            if (strcmp(idName, ignored) == 0)
                return VK_FALSE;

        const char* const severityName =
            (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) ? "ERROR" :
            (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) ? "WARNING" : "INFO";
        S3D_DBGPRINT("[Vulkan] %s (%s): %s\n", severityName, idName, data && data->pMessage ? data->pMessage : "");

        // Errors are expected once the device is lost, until it's recreated (userData is the renderer)
        const RendererNVRHI* const renderer = static_cast<const RendererNVRHI*>(userData);
        assert(!(severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) || (renderer && renderer->IsDeviceLost()));
        (void)renderer;
        return VK_FALSE;
    }
}

/**
 * @brief   GPU timestamp queries implemented with a Vulkan timestamp query pool.
 *
 * @details Timestamps are written into the NVRHI command list's native command buffer (which doesn't affect NVRHI's
 *          state tracking). Each frame slot's queries are reset at the beginning of the frame, when no rendering
 *          scope is open yet (vkCmdResetQueryPool() isn't allowed in one). vkCmdWriteTimestamp() is allowed inside
 *          rendering scopes, but vkCmdCopyQueryPoolResults() isn't, and NVRHI ends its scopes lazily, so instead of
 *          being resolved into a buffer, the results are read on the CPU (vkGetQueryPoolResults()) once the GPU has
 *          finished the frame's submission (see RendererNVRHIVulkan::IsSubmissionComplete()).
 */
class RendererNVRHIVulkan::GPUTimestampQueriesVulkan : public GPUTimestampQueriesNVRHI
{
public:
    GPUTimestampQueriesVulkan(RendererNVRHIVulkan& renderer, const float timestampPeriod)
        : m_Renderer(renderer)
        , m_Vk(*renderer.m_pVk)
        , m_Device(renderer.m_Device)
    {
        VkQueryPoolCreateInfo poolInfo = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };
        poolInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        poolInfo.queryCount = TIMESTAMP_COUNT;
        if (m_Vk.vkCreateQueryPool(m_Device, &poolInfo, nullptr, &m_QueryPool) != VK_SUCCESS)
            m_QueryPool = VK_NULL_HANDLE;

        // timestampPeriod is the number of nanoseconds per tick (e.g. 1 on NVIDIA, ~52 on some Intel GPUs)
        if (timestampPeriod > 0.f)
            m_nFrequency = (unsigned long long)(1e9 / (double)timestampPeriod + 0.5);
    }

    ~GPUTimestampQueriesVulkan()
    {
        if (m_QueryPool != VK_NULL_HANDLE)
            m_Vk.vkDestroyQueryPool(m_Device, m_QueryPool, nullptr);
    }

    const bool IsValid() const { return m_QueryPool != VK_NULL_HANDLE && m_nFrequency != 0; }

    const unsigned int GetFrameSlotCount() const override { return FRAME_SLOT_COUNT; }
    const unsigned int GetTimestampsPerFrameSlot() const override { return TIMESTAMPS_PER_FRAME_SLOT; }

    void BeginFrame(nvrhi::ICommandList* const commandList, const unsigned int frameSlot) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        const VkCommandBuffer commandBuffer = commandList->getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer);
        if (commandBuffer != VK_NULL_HANDLE)
            m_Vk.vkCmdResetQueryPool(commandBuffer, m_QueryPool, frameSlot * TIMESTAMPS_PER_FRAME_SLOT, TIMESTAMPS_PER_FRAME_SLOT);
        m_nTimestampCount[frameSlot] = 0;
    }

    void WriteTimestamp(nvrhi::ICommandList* const commandList, const unsigned int frameSlot, const unsigned int timestamp) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT && timestamp < TIMESTAMPS_PER_FRAME_SLOT);
        // Bottom of pipe: when all previous commands have completed (like D3D12 timestamps and NVRHI's timer queries)
        const VkCommandBuffer commandBuffer = commandList->getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer);
        if (commandBuffer != VK_NULL_HANDLE)
            m_Vk.vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, m_QueryPool, frameSlot * TIMESTAMPS_PER_FRAME_SLOT + timestamp);
    }

    void Resolve(nvrhi::ICommandList* const /*commandList*/, const unsigned int frameSlot, const unsigned int timestampCount) override
    {
        // Nothing to record: GetTimestamps() reads the results on the CPU
        assert(frameSlot < FRAME_SLOT_COUNT && timestampCount <= TIMESTAMPS_PER_FRAME_SLOT);
        m_nTimestampCount[frameSlot] = timestampCount;
        m_nResolvedFrameSlot = frameSlot;
    }

    void SignalFrameSubmitted(const unsigned long long frameIndex) override
    {
        // Called after the frame's command list has been submitted
        m_nSubmittedFrame[m_nResolvedFrameSlot] = frameIndex;
        m_nSubmissionID[m_nResolvedFrameSlot] = m_Renderer.GetLastFrameSubmissionID();
    }

    const bool IsFrameComplete(const unsigned long long frameIndex) const override
    {
        // (On a lost device, this returns true, and GetTimestamps() returns nullptr)
        for (unsigned int slot = 0; slot < FRAME_SLOT_COUNT; slot++)
            if (m_nSubmittedFrame[slot] == frameIndex)
                return m_Renderer.IsSubmissionComplete(m_nSubmissionID[slot]);

        return false;
    }

    const unsigned long long* const GetTimestamps(const unsigned int frameSlot) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        if (m_Renderer.IsDeviceLost())
            return nullptr;

        const unsigned int first = frameSlot * TIMESTAMPS_PER_FRAME_SLOT;
        const unsigned int count = m_nTimestampCount[frameSlot];
        if (count == 0)
            return &m_arrTimestamps[first];

        // Value and availability pairs: a timestamp may not have been written (a marker which wasn't popped in the
        // frame it was pushed in, whose result the profiler discards), in which case it's unavailable and reads as 0
        struct Result { uint64_t value; uint64_t available; };
        Result results[TIMESTAMPS_PER_FRAME_SLOT];
        const VkResult result = m_Vk.vkGetQueryPoolResults(m_Device, m_QueryPool, first, count, count * sizeof(Result), results,
            sizeof(Result), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
        if (result == VK_ERROR_DEVICE_LOST)
            m_Renderer.OnDeviceLost("vkGetQueryPoolResults");
        if (result != VK_SUCCESS && result != VK_NOT_READY)
            return nullptr;

        for (unsigned int n = 0; n < count; n++)
            m_arrTimestamps[first + n] = results[n].available ? results[n].value : 0;

        return &m_arrTimestamps[first];
    }

    const unsigned long long GetFrequency(const unsigned int /*frameSlot*/) const override
    {
        return m_nFrequency;
    }

private:
    // More frame slots than frames in flight, so that results are always available before a slot is reused
    enum { FRAME_SLOT_COUNT = MaxFramesInFlight + 1 };
    enum { TIMESTAMPS_PER_FRAME_SLOT = 512 };
    enum { TIMESTAMP_COUNT = FRAME_SLOT_COUNT * TIMESTAMPS_PER_FRAME_SLOT };

    RendererNVRHIVulkan&        m_Renderer;
    const VulkanFunctions&      m_Vk;
    const VkDevice              m_Device;
    VkQueryPool                 m_QueryPool = VK_NULL_HANDLE;
    unsigned long long          m_nFrequency = 0;

    unsigned int                m_nTimestampCount[FRAME_SLOT_COUNT] = {};   // Timestamps used by the frame in each slot
    unsigned int                m_nResolvedFrameSlot = 0;                   // Slot of the last resolved frame
    unsigned long long          m_nSubmittedFrame[FRAME_SLOT_COUNT] = {};   // Frame index submitted in each slot
    unsigned long long          m_nSubmissionID[FRAME_SLOT_COUNT] = {};     // NVRHI submission ID of that frame
    unsigned long long          m_arrTimestamps[TIMESTAMP_COUNT] = {};      // Results read by GetTimestamps()
};

RendererNVRHIVulkan::RendererNVRHIVulkan()
    : m_pVk(new VulkanFunctions())
{
    m_eAPI = API_NVRHI_VULKAN;
}

RendererNVRHIVulkan::~RendererNVRHIVulkan()
{
    ReleaseDeviceObjects();

    DestroySwapChain();
    DestroyDevice();
}

void RendererNVRHIVulkan::Initialize(void* hWnd)
{
    m_pPlatform = VulkanPlatformNVRHI::Create(hWnd);

    // The surface is created before selecting the physical device, which needs a queue family that presents to it
    if (!LoadVulkan() || !CreateInstance() || !CreateSurface() || !SelectPhysicalDevice() || !CreateDevice())
    {
        S3D_DBGPRINT("Error: could not initialize Vulkan\n");
        assert(false);
        return;
    }

    // The client resizes the back buffers through SetDisplayResolution(), so start with the size of the window
    const Vec2i size = GetWindowSize();
    CreateSwapChain(size[0] > 0 ? size[0] : 1280, size[1] > 0 ? size[1] : 720);

    RendererNVRHI::Initialize(hWnd);
}

////////////////////////////////////////
// Instance and device

const bool RendererNVRHIVulkan::LoadVulkan()
{
#if _DEBUG
    // The vendored validation layer (see the class documentation; CreateInstance() warns if it's missing)
    m_pPlatform->AddValidationLayerPath();
#endif

    // The Vulkan loader is installed with the GPU driver
    m_pVk->vkGetInstanceProcAddr = m_pPlatform->LoadVulkanLibrary();
    if (!m_pVk->vkGetInstanceProcAddr)
        return false;

#define S3D_VK_LOAD_GLOBAL_FUNCTION(name) m_pVk->name = (PFN_##name)m_pVk->vkGetInstanceProcAddr(VK_NULL_HANDLE, #name);
    S3D_VK_GLOBAL_FUNCTIONS(S3D_VK_LOAD_GLOBAL_FUNCTION)
#undef S3D_VK_LOAD_GLOBAL_FUNCTION

    return m_pVk->vkCreateInstance != nullptr;
}

const bool RendererNVRHIVulkan::CreateInstance()
{
    uint32_t count = 0;
    m_pVk->vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> available(count);
    m_pVk->vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());

    m_arrInstanceExtensions = { VK_KHR_SURFACE_EXTENSION_NAME, m_pPlatform->GetSurfaceExtensionName() };
    if (!HasExtension(available, m_arrInstanceExtensions[1].c_str()))
    {
        S3D_DBGPRINT("Error: the Vulkan instance doesn't support %s\n", m_arrInstanceExtensions[1].c_str());
        return false;
    }

    // Debug messages and markers (PIX/RenderDoc style profile markers, see ProfilerNVRHI)
    const bool debugUtils = HasExtension(available, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    if (debugUtils)
        m_arrInstanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

    std::vector<const char*> layers;
#if _DEBUG
    m_pVk->vkEnumerateInstanceLayerProperties(&count, nullptr);
    std::vector<VkLayerProperties> availableLayers(count);
    m_pVk->vkEnumerateInstanceLayerProperties(&count, availableLayers.data());
    if (std::any_of(availableLayers.begin(), availableLayers.end(),
        [](const VkLayerProperties& layer) { return strcmp(layer.layerName, ValidationLayerName) == 0; }))
        layers.push_back(ValidationLayerName);
    else
        S3D_DBGPRINT("Warning: the Vulkan validation layer (%s) is not available\n", ValidationLayerName);
#endif

    std::vector<const char*> extensions;
    for (const std::string& ext : m_arrInstanceExtensions)
        extensions.push_back(ext.c_str());

    VkApplicationInfo appInfo = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
    appInfo.pApplicationName = "GITechDemo";
    appInfo.pEngineName = "Synesthesia3D";
    appInfo.apiVersion = VK_API_VERSION_1_3;

    VkInstanceCreateInfo instanceInfo = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = (uint32_t)extensions.size();
    instanceInfo.ppEnabledExtensionNames = extensions.data();
    instanceInfo.enabledLayerCount = (uint32_t)layers.size();
    instanceInfo.ppEnabledLayerNames = layers.data();

    const VkResult result = m_pVk->vkCreateInstance(&instanceInfo, nullptr, &m_Instance);
    if (result != VK_SUCCESS)
    {
        S3D_DBGPRINT("Error: vkCreateInstance failed (VkResult %d)\n", result);
        return false;
    }

#define S3D_VK_LOAD_INSTANCE_FUNCTION(name) m_pVk->name = (PFN_##name)m_pVk->vkGetInstanceProcAddr(m_Instance, #name);
    S3D_VK_INSTANCE_FUNCTIONS(S3D_VK_LOAD_INSTANCE_FUNCTION)
#undef S3D_VK_LOAD_INSTANCE_FUNCTION

#if _DEBUG
    if (debugUtils && !layers.empty())
    {
        VkDebugUtilsMessengerCreateInfoEXT messengerInfo = { VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT };
        messengerInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        messengerInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        messengerInfo.pfnUserCallback = DebugMessengerCallback;
        messengerInfo.pUserData = static_cast<RendererNVRHI*>(this);
        m_pVk->vkCreateDebugUtilsMessengerEXT(m_Instance, &messengerInfo, nullptr, &m_DebugMessenger);
    }
#endif

    return true;
}

const bool RendererNVRHIVulkan::CreateSurface()
{
    const VkResult result = m_pPlatform->CreateSurface(m_Instance, m_pVk->vkGetInstanceProcAddr, m_Surface);
    if (result != VK_SUCCESS)
    {
        S3D_DBGPRINT("Error: could not create the Vulkan surface (VkResult %d)\n", result);
        m_Surface = VK_NULL_HANDLE;
        return false;
    }

    return true;
}

const bool RendererNVRHIVulkan::SelectPhysicalDevice()
{
    uint32_t count = 0;
    m_pVk->vkEnumeratePhysicalDevices(m_Instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    m_pVk->vkEnumeratePhysicalDevices(m_Instance, &count, devices.data());

    // Prefer discrete GPUs (like the DXGI backends' high performance adapter preference)
    int bestScore = -1;
    for (const VkPhysicalDevice device : devices)
    {
        VkPhysicalDeviceProperties props = {};
        m_pVk->vkGetPhysicalDeviceProperties(device, &props);

        // Vulkan 1.3 with the features required by NVRHI (timeline semaphores, dynamic rendering) and by the shaders
        // (scalar block layouts, see CreateDevice()), and the swap chain extension
        VkPhysicalDeviceVulkan13Features features13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
        VkPhysicalDeviceVulkan12Features features12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
        features12.pNext = &features13;
        VkPhysicalDeviceFeatures2 features = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
        features.pNext = &features12;
        if (props.apiVersion >= VK_API_VERSION_1_3)
            m_pVk->vkGetPhysicalDeviceFeatures2(device, &features);

        uint32_t extCount = 0;
        m_pVk->vkEnumerateDeviceExtensionProperties(device, nullptr, &extCount, nullptr);
        std::vector<VkExtensionProperties> extensions(extCount);
        m_pVk->vkEnumerateDeviceExtensionProperties(device, nullptr, &extCount, extensions.data());

        // A queue family which supports graphics and presentation to the window's surface
        uint32_t familyCount = 0;
        m_pVk->vkGetPhysicalDeviceQueueFamilyProperties(device, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        m_pVk->vkGetPhysicalDeviceQueueFamilyProperties(device, &familyCount, families.data());
        uint32_t graphicsFamily = ~0u;
        for (uint32_t f = 0; f < familyCount && graphicsFamily == ~0u; f++)
        {
            VkBool32 presentSupported = VK_FALSE;
            if ((families[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
                m_pVk->vkGetPhysicalDeviceSurfaceSupportKHR(device, f, m_Surface, &presentSupported) == VK_SUCCESS && presentSupported)
                graphicsFamily = f;
        }

        const bool suitable = props.apiVersion >= VK_API_VERSION_1_3 && features12.timelineSemaphore && features12.scalarBlockLayout &&
            features13.dynamicRendering &&
            HasExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME) && graphicsFamily != ~0u;

        S3D_DBGPRINT("Info: Vulkan device \"%s\" (Vulkan %u.%u.%u)%s\n", props.deviceName, VK_API_VERSION_MAJOR(props.apiVersion),
            VK_API_VERSION_MINOR(props.apiVersion), VK_API_VERSION_PATCH(props.apiVersion), suitable ? "" : ": not suitable");
        if (!suitable)
            continue;

        const int score = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 :
            props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
        if (score > bestScore)
        {
            bestScore = score;
            m_PhysicalDevice = device;
            m_nGraphicsQueueFamily = graphicsFamily;
        }
    }

    if (m_PhysicalDevice == VK_NULL_HANDLE)
    {
        S3D_DBGPRINT("Error: no suitable Vulkan device (Vulkan 1.3 with timeline semaphores, dynamic rendering, scalar block layouts and presentation support)\n");
        return false;
    }

    VkPhysicalDeviceProperties props = {};
    m_pVk->vkGetPhysicalDeviceProperties(m_PhysicalDevice, &props);
    S3D_DBGPRINT("Info: using Vulkan device \"%s\"\n", props.deviceName);
    return true;
}

const bool RendererNVRHIVulkan::CreateDevice()
{
    uint32_t extCount = 0;
    m_pVk->vkEnumerateDeviceExtensionProperties(m_PhysicalDevice, nullptr, &extCount, nullptr);
    std::vector<VkExtensionProperties> available(extCount);
    m_pVk->vkEnumerateDeviceExtensionProperties(m_PhysicalDevice, nullptr, &extCount, available.data());

    m_arrDeviceExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    // sRGB views of the swap chain images (see CreateSwapChain())
    m_bSwapChainMutableFormat = HasExtension(available, VK_KHR_SWAPCHAIN_MUTABLE_FORMAT_EXTENSION_NAME);
    if (m_bSwapChainMutableFormat)
        m_arrDeviceExtensions.push_back(VK_KHR_SWAPCHAIN_MUTABLE_FORMAT_EXTENSION_NAME);
    else
        S3D_DBGPRINT("Warning: %s is not supported, sRGB writes to the back buffer will be linear\n", VK_KHR_SWAPCHAIN_MUTABLE_FORMAT_EXTENSION_NAME);

    std::vector<const char*> extensions;
    for (const std::string& ext : m_arrDeviceExtensions)
        extensions.push_back(ext.c_str());

    // Optional features which the client's resources and render states use, where supported
    VkPhysicalDeviceFeatures supported = {};
    m_pVk->vkGetPhysicalDeviceFeatures(m_PhysicalDevice, &supported);
    VkPhysicalDeviceFeatures enabled = {};
    enabled.samplerAnisotropy = supported.samplerAnisotropy;
    enabled.textureCompressionBC = supported.textureCompressionBC;    // DDS textures
    enabled.fillModeNonSolid = supported.fillModeNonSolid;            // Wireframe
    enabled.depthBiasClamp = supported.depthBiasClamp;
    enabled.depthClamp = supported.depthClamp;
    enabled.independentBlend = supported.independentBlend;
    enabled.imageCubeArray = supported.imageCubeArray;

    VkPhysicalDeviceVulkan12Features features12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
    features12.timelineSemaphore = VK_TRUE;   // Required by NVRHI
    // The constant buffers use the D3D packing rules (-fvk-use-dx-layout, see ShaderCompilerNVRHI), where a member can
    // be placed in the unused part of the previous array's last 16 byte register, which only scalar block layouts allow
    features12.scalarBlockLayout = VK_TRUE;

    // NVRHI renders with dynamic rendering (vkCmdBeginRendering), without render pass objects
    VkPhysicalDeviceVulkan13Features features13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
    features13.dynamicRendering = VK_TRUE;
    features12.pNext = &features13;

    VkPhysicalDeviceFeatures2 features = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
    features.pNext = &features12;
    features.features = enabled;

    const float queuePriority = 1.f;
    VkDeviceQueueCreateInfo queueInfo = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
    queueInfo.queueFamilyIndex = m_nGraphicsQueueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &queuePriority;

    VkDeviceCreateInfo deviceInfo = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
    deviceInfo.pNext = &features;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    deviceInfo.enabledExtensionCount = (uint32_t)extensions.size();
    deviceInfo.ppEnabledExtensionNames = extensions.data();

    const VkResult result = m_pVk->vkCreateDevice(m_PhysicalDevice, &deviceInfo, nullptr, &m_Device);
    if (result != VK_SUCCESS)
    {
        S3D_DBGPRINT("Error: vkCreateDevice failed (VkResult %d)\n", result);
        return false;
    }

#define S3D_VK_LOAD_DEVICE_FUNCTION(name) m_pVk->name = (PFN_##name)m_pVk->vkGetDeviceProcAddr(m_Device, #name);
    S3D_VK_DEVICE_FUNCTIONS(S3D_VK_LOAD_DEVICE_FUNCTION)
#undef S3D_VK_LOAD_DEVICE_FUNCTION

    m_pVk->vkGetDeviceQueue(m_Device, m_nGraphicsQueueFamily, 0, &m_GraphicsQueue);

    // NVRHI device
    std::vector<const char*> instanceExtensions;
    for (const std::string& ext : m_arrInstanceExtensions)
        instanceExtensions.push_back(ext.c_str());

    nvrhi::vulkan::DeviceDesc deviceDesc;
    deviceDesc.errorCB = GetMessageCallback();
    deviceDesc.instance = m_Instance;
    deviceDesc.physicalDevice = m_PhysicalDevice;
    deviceDesc.device = m_Device;
    deviceDesc.graphicsQueue = m_GraphicsQueue;
    deviceDesc.graphicsQueueIndex = (int)m_nGraphicsQueueFamily;
    deviceDesc.instanceExtensions = instanceExtensions.data();
    deviceDesc.numInstanceExtensions = instanceExtensions.size();
    deviceDesc.deviceExtensions = extensions.data();
    deviceDesc.numDeviceExtensions = extensions.size();
#if _DEBUG
    deviceDesc.logBufferLifetime = true;
#endif

    m_pVulkanDevice = nvrhi::vulkan::createDevice(deviceDesc);
    if (!m_pVulkanDevice)
    {
        S3D_DBGPRINT("Error: nvrhi::vulkan::createDevice failed\n");
        return false;
    }

    m_pDevice = m_pVulkanDevice;
#if _DEBUG
    m_pDevice = nvrhi::validation::createValidationLayer(m_pDevice);
#endif

    // GPU timestamps for the profiler. The graphics queue family must support timestamps (timestampValidBits > 0).
    uint32_t familyCount = 0;
    m_pVk->vkGetPhysicalDeviceQueueFamilyProperties(m_PhysicalDevice, &familyCount, nullptr);
    std::vector<VkQueueFamilyProperties> families(familyCount);
    m_pVk->vkGetPhysicalDeviceQueueFamilyProperties(m_PhysicalDevice, &familyCount, families.data());
    VkPhysicalDeviceProperties props = {};
    m_pVk->vkGetPhysicalDeviceProperties(m_PhysicalDevice, &props);

    if (m_nGraphicsQueueFamily < familyCount && families[m_nGraphicsQueueFamily].timestampValidBits > 0)
    {
        std::unique_ptr<GPUTimestampQueriesVulkan> timestampQueries(
            new GPUTimestampQueriesVulkan(*this, props.limits.timestampPeriod));
        if (timestampQueries->IsValid())
            m_pTimestampQueries = std::move(timestampQueries);
    }
    if (!m_pTimestampQueries)
        S3D_DBGPRINT("Warning: GPU timestamp queries are not available, GPU profiling is disabled\n");

    return true;
}

void RendererNVRHIVulkan::DestroyLogicalDevice()
{
    // The GPU is idle at this point, or the device is lost (see DestroySwapChain())
    m_pTimestampQueries.reset();

    m_pDevice = nullptr;
    m_pVulkanDevice = nullptr;

    if (m_Device != VK_NULL_HANDLE)
        m_pVk->vkDestroyDevice(m_Device, nullptr);
    m_Device = VK_NULL_HANDLE;
    m_GraphicsQueue = VK_NULL_HANDLE;
}

void RendererNVRHIVulkan::DestroyDevice()
{
    DestroyLogicalDevice();

    if (m_Surface != VK_NULL_HANDLE)
        m_pVk->vkDestroySurfaceKHR(m_Instance, m_Surface, nullptr);
    m_Surface = VK_NULL_HANDLE;

    if (m_DebugMessenger != VK_NULL_HANDLE)
        m_pVk->vkDestroyDebugUtilsMessengerEXT(m_Instance, m_DebugMessenger, nullptr);
    m_DebugMessenger = VK_NULL_HANDLE;

    if (m_Instance != VK_NULL_HANDLE)
        m_pVk->vkDestroyInstance(m_Instance, nullptr);
    m_Instance = VK_NULL_HANDLE;

    // Unloads the Vulkan loader
    m_pPlatform.reset();
}

////////////////////////////////////////
// Device loss

const bool RendererNVRHIVulkan::IsDeviceLost() const
{
    if (m_bDeviceRecreationPending || m_bDeviceLost)
        return true;

    // Like DXGI's GetDeviceRemovedReason(): querying the graphics queue's timeline semaphore (which NVRHI signals with
    // each submission) fails on a lost device. Through the C API, since NVRHI's vulkan.hpp calls throw instead.
    if (m_Device == VK_NULL_HANDLE || !m_pVulkanDevice)
        return false;

    uint64_t value = 0;
    return m_pVk->vkGetSemaphoreCounterValue(m_Device, m_pVulkanDevice->getQueueSemaphore(nvrhi::CommandQueue::Graphics), &value) == VK_ERROR_DEVICE_LOST;
}

void RendererNVRHIVulkan::OnDeviceLost(const char* const call)
{
    if (!m_bDeviceLost.exchange(true))
        S3D_DBGPRINT("Warning: %s returned VK_ERROR_DEVICE_LOST\n", call);
    (void)call;
}

const bool RendererNVRHIVulkan::IsSubmissionComplete(const unsigned long long submissionID) const
{
    if (m_Device == VK_NULL_HANDLE || !m_pVulkanDevice)
        return true;

    uint64_t value = 0;
    const VkResult result = m_pVk->vkGetSemaphoreCounterValue(m_Device, m_pVulkanDevice->getQueueSemaphore(nvrhi::CommandQueue::Graphics), &value);
    return result != VK_SUCCESS || value >= submissionID;
}

const bool RendererNVRHIVulkan::WaitForSubmission(const unsigned long long submissionID)
{
    if (m_Device == VK_NULL_HANDLE || !m_pVulkanDevice || submissionID == 0)
        return true;

    // Instead of NVRHI's waitEventQuery(), which throws vk::DeviceLostError on a lost device. In 100 ms steps, in case
    // a lost device isn't reported by vkWaitSemaphores() itself.
    const VkSemaphore semaphore = m_pVulkanDevice->getQueueSemaphore(nvrhi::CommandQueue::Graphics);
    const uint64_t value = submissionID;
    VkSemaphoreWaitInfo waitInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO };
    waitInfo.semaphoreCount = 1;
    waitInfo.pSemaphores = &semaphore;
    waitInfo.pValues = &value;

    for (;;)
    {
        const VkResult result = m_pVk->vkWaitSemaphores(m_Device, &waitInfo, 100000000ull);
        if (result == VK_SUCCESS)
            return true;

        if (result != VK_TIMEOUT)
        {
            OnDeviceLost("vkWaitSemaphores");
            return false;
        }

        if (IsDeviceLost())
            return false;
    }
}

const bool RendererNVRHIVulkan::RecreateDevice()
{
    // Stays set until recreation succeeds, so that a failed attempt is retried (instead of rendering without a device)
    m_bDeviceRecreationPending = true;

    // The logical device is recreated unless an earlier attempt already did that, and only the swap chain is missing
    // (e.g. the window is minimized)
    uint64_t value = 0;
    const bool deviceLost = m_bDeviceLost || m_Device == VK_NULL_HANDLE || !m_pVulkanDevice ||
        m_pVk->vkGetSemaphoreCounterValue(m_Device, m_pVulkanDevice->getQueueSemaphore(nvrhi::CommandQueue::Graphics), &value) == VK_ERROR_DEVICE_LOST;
    if (deviceLost)
    {
        S3D_DBGPRINT("Warning: the Vulkan device was lost, recreating it\n");

        // Release everything created with the lost device (CPU side copies of the resources are kept). The instance,
        // the surface and the Vulkan loader are kept.
        ReleaseGPUResources();
        DestroySwapChain();
        DestroyLogicalDevice();
        m_bDeviceLost = false;

        // The physical device is selected again (e.g. after a driver update, the device may be a different one)
        m_PhysicalDevice = VK_NULL_HANDLE;
        m_nGraphicsQueueFamily = ~0u;
        if (!SelectPhysicalDevice() || !CreateDevice())
        {
            S3D_DBGPRINT("Error: recreating the Vulkan device failed\n");
            DestroyLogicalDevice();
            return false;
        }
    }

    if (m_SwapChain == VK_NULL_HANDLE)
    {
        const Vec2i size = GetWindowSize();
        if (!CreateSwapChain(size[0], size[1]))
            return false; // Retried at the next frame (without recreating the device again)
    }

    // Recreate the GPU objects of all resources
    m_bDeviceRecreationPending = false;
    RecreateGPUResources();

    S3D_DBGPRINT("Info: the Vulkan device was recreated\n");
    return true;
}

////////////////////////////////////////
// Swap chain

const Vec2i RendererNVRHIVulkan::GetWindowSize() const
{
    unsigned int width = 0, height = 0;
    m_pPlatform->GetWindowSize(width, height);
    return Vec2i(width, height);
}

const bool RendererNVRHIVulkan::CreateSwapChain(const unsigned int width, const unsigned int height)
{
    VkSurfaceCapabilitiesKHR caps = {};
    m_pVk->vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, m_Surface, &caps);

    // On most platforms (e.g. Windows), the swap chain must match the window's size (currentExtent), which is 0x0
    // while it's minimized. Others (e.g. Wayland) report 0xFFFFFFFF and use the requested size.
    VkExtent2D extent = caps.currentExtent;
    if (extent.width == 0xFFFFFFFF)
    {
        extent.width = Math::clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = Math::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0)
        return false;

    // RGBA8 like the DXGI backends, or BGRA8 (see GetBackBufferFormat())
    uint32_t count = 0;
    m_pVk->vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, m_Surface, &count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    m_pVk->vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, m_Surface, &count, formats.data());
    const auto hasFormat = [&](const VkFormat format)
    {
        return std::any_of(formats.begin(), formats.end(), [format](const VkSurfaceFormatKHR& f)
            { return f.format == format && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR; });
    };
    if (hasFormat(VK_FORMAT_R8G8B8A8_UNORM))
    {
        m_eSwapChainFormatVk = VK_FORMAT_R8G8B8A8_UNORM;
        m_eSwapChainFormat = nvrhi::Format::RGBA8_UNORM;
    }
    else if (hasFormat(VK_FORMAT_B8G8R8A8_UNORM))
    {
        m_eSwapChainFormatVk = VK_FORMAT_B8G8R8A8_UNORM;
        m_eSwapChainFormat = nvrhi::Format::BGRA8_UNORM;
    }
    else
    {
        S3D_DBGPRINT("Error: the surface supports neither RGBA8_UNORM nor BGRA8_UNORM\n");
        assert(false);
        return false;
    }

    // VSync: FIFO (always supported). Otherwise IMMEDIATE (tearing, like DXGI_PRESENT_ALLOW_TEARING), or MAILBOX.
    m_pVk->vkGetPhysicalDeviceSurfacePresentModesKHR(m_PhysicalDevice, m_Surface, &count, nullptr);
    std::vector<VkPresentModeKHR> presentModes(count);
    m_pVk->vkGetPhysicalDeviceSurfacePresentModesKHR(m_PhysicalDevice, m_Surface, &count, presentModes.data());
    const auto hasPresentMode = [&](const VkPresentModeKHR mode) { return std::find(presentModes.begin(), presentModes.end(), mode) != presentModes.end(); };
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!GetVSyncStatus())
    {
        if (hasPresentMode(VK_PRESENT_MODE_IMMEDIATE_KHR))
            presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
        else if (hasPresentMode(VK_PRESENT_MODE_MAILBOX_KHR))
            presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
    }

    uint32_t imageCount = Math::Max(caps.minImageCount, 3u);
    if (caps.maxImageCount > 0)
        imageCount = Math::Min(imageCount, caps.maxImageCount);

    VkSwapchainCreateInfoKHR swapChainInfo = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
    swapChainInfo.surface = m_Surface;
    swapChainInfo.minImageCount = imageCount;
    swapChainInfo.imageFormat = m_eSwapChainFormatVk;
    swapChainInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    swapChainInfo.imageExtent = extent;
    swapChainInfo.imageArrayLayers = 1;
    swapChainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    swapChainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapChainInfo.preTransform = caps.currentTransform;
    swapChainInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    swapChainInfo.presentMode = presentMode;
    swapChainInfo.clipped = VK_TRUE;
    swapChainInfo.oldSwapchain = m_SwapChain;

    // The swap chain images can also be viewed as sRGB (sRGB writes, see RenderState::SetSRGBWriteEnabled())
    const VkFormat viewFormats[] = { m_eSwapChainFormatVk, nvrhi::vulkan::convertFormat(GetSRGBFormatNVRHI(m_eSwapChainFormat)) };
    VkImageFormatListCreateInfo formatList = { VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO };
    formatList.viewFormatCount = 2;
    formatList.pViewFormats = viewFormats;
    if (m_bSwapChainMutableFormat)
    {
        swapChainInfo.flags |= VK_SWAPCHAIN_CREATE_MUTABLE_FORMAT_BIT_KHR;
        swapChainInfo.pNext = &formatList;
    }

    VkSwapchainKHR swapChain = VK_NULL_HANDLE;
    const VkResult result = m_pVk->vkCreateSwapchainKHR(m_Device, &swapChainInfo, nullptr, &swapChain);

    // The old swap chain is retired either way (see ReleaseSwapChainResources())
    if (m_SwapChain != VK_NULL_HANDLE)
        m_pVk->vkDestroySwapchainKHR(m_Device, m_SwapChain, nullptr);
    m_SwapChain = swapChain;

    if (result != VK_SUCCESS)
    {
        S3D_DBGPRINT("Error: vkCreateSwapchainKHR failed (VkResult %d)\n", result);
        m_SwapChain = VK_NULL_HANDLE;
        return false;
    }

    m_tSwapChainExtent = extent;
    m_bSwapChainOutOfDate = false;
    m_bSwapChainVSync = GetVSyncStatus();

    m_pVk->vkGetSwapchainImagesKHR(m_Device, m_SwapChain, &count, nullptr);
    m_arrSwapChainImages.resize(count);
    m_pVk->vkGetSwapchainImagesKHR(m_Device, m_SwapChain, &count, m_arrSwapChainImages.data());

    // NVRHI handles and framebuffers (linear and sRGB) of the images, like the DXGI back buffers
    m_RhiSwapChainBuffers.resize(count);
    m_arrSwapChainFramebuffers.resize(count * 2);
    for (uint32_t n = 0; n < count; n++)
    {
        nvrhi::TextureDesc textureDesc;
        textureDesc.width = extent.width;
        textureDesc.height = extent.height;
        textureDesc.format = m_eSwapChainFormat;
        textureDesc.debugName = "SwapChainBuffer";
        textureDesc.isRenderTarget = true;
        textureDesc.isUAV = false;
        textureDesc.initialState = nvrhi::ResourceStates::Present;
        textureDesc.keepInitialState = true;

        m_RhiSwapChainBuffers[n] = m_pDevice->createHandleForNativeTexture(nvrhi::ObjectTypes::VK_Image, nvrhi::Object(m_arrSwapChainImages[n]), textureDesc);
        assert(m_RhiSwapChainBuffers[n]);

        for (unsigned int srgb = 0; srgb < 2; srgb++)
        {
            nvrhi::FramebufferDesc fbDesc;
            fbDesc.addColorAttachment(
                nvrhi::FramebufferAttachment()
                .setTexture(m_RhiSwapChainBuffers[n])
                .setFormat(srgb && m_bSwapChainMutableFormat ? GetSRGBFormatNVRHI(m_eSwapChainFormat) : m_eSwapChainFormat)
            );
            m_arrSwapChainFramebuffers[n * 2 + srgb] = m_pDevice->createFramebuffer(fbDesc);
            assert(m_arrSwapChainFramebuffers[n * 2 + srgb]);
        }
    }

    // One present semaphore per image, and one more acquire semaphore than images (an image is acquired before the
    // previous acquire semaphore of the same index has necessarily been waited for)
    VkSemaphoreCreateInfo semaphoreInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
    m_arrPresentSemaphores.resize(count, VK_NULL_HANDLE);
    m_arrAcquireSemaphores.resize(count + 1, VK_NULL_HANDLE);
    for (VkSemaphore& semaphore : m_arrPresentSemaphores)
        m_pVk->vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &semaphore);
    for (VkSemaphore& semaphore : m_arrAcquireSemaphores)
        m_pVk->vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &semaphore);
    m_nAcquireSemaphoreIndex = 0;
    m_bImageAcquired = false;

    S3D_DBGPRINT("Info: swap chain %ux%u, %u images, %s, %s\n", extent.width, extent.height, count,
        m_eSwapChainFormat == nvrhi::Format::RGBA8_UNORM ? "RGBA8" : "BGRA8",
        presentMode == VK_PRESENT_MODE_FIFO_KHR ? "FIFO" : (presentMode == VK_PRESENT_MODE_IMMEDIATE_KHR ? "IMMEDIATE" : "MAILBOX"));

    return true;
}

void RendererNVRHIVulkan::ReleaseSwapChainResources()
{
    // Make sure that the GPU and the presentation engine are done with the images and semaphores (a lost device has no
    // work left, and NVRHI's waitForIdle() returns right away)
    if (m_pDevice && !IsDeviceLost())
        WaitForGPUIdle();
    RunGarbageCollection();

    while (!m_FramesInFlight.empty())
        m_FramesInFlight.pop();

    m_arrSwapChainFramebuffers.clear();
    m_RhiSwapChainBuffers.clear();
    m_arrSwapChainImages.clear();

    for (VkSemaphore semaphore : m_arrPresentSemaphores)
        m_pVk->vkDestroySemaphore(m_Device, semaphore, nullptr);
    for (VkSemaphore semaphore : m_arrAcquireSemaphores)
        m_pVk->vkDestroySemaphore(m_Device, semaphore, nullptr);
    m_arrPresentSemaphores.clear();
    m_arrAcquireSemaphores.clear();
    m_bImageAcquired = false;
}

const bool RendererNVRHIVulkan::RecreateSwapChain(const unsigned int width, const unsigned int height)
{
    // While the window is minimized, its surface has no area and no swap chain can be created. The current one is kept
    // (out of date) until then: without its framebuffers, BeginFrame() would stop before WaitForBackBuffer(), which is
    // where the swap chain is recreated once the window is restored.
    VkSurfaceCapabilitiesKHR caps = {};
    m_pVk->vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, m_Surface, &caps);
    if (m_SwapChain != VK_NULL_HANDLE && (caps.currentExtent.width == 0 || caps.currentExtent.height == 0))
    {
        m_bSwapChainOutOfDate = true;
        return false;
    }

    ReleaseSwapChainResources();
    return CreateSwapChain(width, height);
}

void RendererNVRHIVulkan::DestroySwapChain()
{
    if (m_Device == VK_NULL_HANDLE)
        return;

    ReleaseSwapChainResources();

    if (m_SwapChain != VK_NULL_HANDLE)
        m_pVk->vkDestroySwapchainKHR(m_Device, m_SwapChain, nullptr);
    m_SwapChain = VK_NULL_HANDLE;
}

const bool RendererNVRHIVulkan::ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate)
{
    (void)refreshRate;
    if (fullscreen)
        S3D_DBGPRINT("Warning: exclusive fullscreen mode is not supported on Vulkan, staying in windowed mode\n");

    // The swap chain is recreated (it follows the window's size, and the present mode depends on vsync). If the window
    // is minimized, that's deferred to WaitForBackBuffer(), which also handles vsync changes on their own.
    const bool created = RecreateSwapChain(size[0], size[1]);

    S3D_DBGPRINT("Info: display mode %ux%u, windowed (requested %dx%d, %s)\n",
        m_tSwapChainExtent.width, m_tSwapChainExtent.height, size[0], size[1], fullscreen ? "fullscreen" : "windowed");

    return created;
}

nvrhi::IFramebuffer* const RendererNVRHIVulkan::GetBackBufferFramebuffer(const bool srgb) const
{
    if (m_SwapChain == VK_NULL_HANDLE || m_arrSwapChainFramebuffers.empty())
        return nullptr;

    return m_arrSwapChainFramebuffers[m_nImageIndex * 2 + (srgb ? 1 : 0)];
}

const Vec2i RendererNVRHIVulkan::GetBackBufferSize() const
{
    return Vec2i(m_tSwapChainExtent.width, m_tSwapChainExtent.height);
}

const PixelFormat RendererNVRHIVulkan::GetBackBufferFormat() const
{
    return m_eSwapChainFormat == nvrhi::Format::BGRA8_UNORM ? PF_A8R8G8B8 : PF_A8B8G8R8;
}

#if NVRHI_VULKAN_EMULATE_X8_FORMATS
const nvrhi::Format RendererNVRHIVulkan::GetTextureFormatNVRHI(const PixelFormat pixelFormat) const
{
    // Vulkan has no X8 formats (NVRHI converts BGRX8_UNORM to VK_FORMAT_UNDEFINED), see NVRHI_VULKAN_EMULATE_X8_FORMATS
    if (pixelFormat == PF_X8R8G8B8)
        return nvrhi::Format::BGRA8_UNORM;

    return RendererNVRHI::GetTextureFormatNVRHI(pixelFormat);
}

const bool RendererNVRHIVulkan::IsAlphaEmulated(const PixelFormat pixelFormat) const
{
    return pixelFormat == PF_X8R8G8B8;
}
#endif

////////////////////////////////////////
// Frames

const bool RendererNVRHIVulkan::RecreateOutOfDateSwapChain()
{
    const Vec2i previousSize = GetBackBufferSize();
    const Vec2i size = GetWindowSize();
    const bool created = RecreateSwapChain(size[0], size[1]);

    // Like RendererNVRHI::ChangeDisplayMode(): render targets sized relative to the back buffer follow its new size.
    // Otherwise, the client's later SetDisplayResolution() to the window size wouldn't rebind them, since the back
    // buffers would already have that size.
    if (created && GetBackBufferSize() != previousSize)
        RebindDynamicRenderTargets();

    return created;
}

const bool RendererNVRHIVulkan::WaitForBackBuffer()
{
    // Frame pacing: wait until the GPU has finished the frame submitted MaxFramesInFlight frames ago. If the device is
    // lost, the frame is skipped, and the next BeginFrame() recreates the device.
    while (m_FramesInFlight.size() >= MaxFramesInFlight)
    {
        const unsigned long long submissionID = m_FramesInFlight.front();
        m_FramesInFlight.pop();
        if (!WaitForSubmission(submissionID))
            return false;
    }

    // Unlike DXGI's sync interval, vsync is part of the swap chain (its present mode), and changing it alone doesn't go
    // through ApplyDisplayMode() (see RendererNVRHI::SetDisplayResolution())
    if (m_SwapChain != VK_NULL_HANDLE && m_bSwapChainVSync != GetVSyncStatus())
        m_bSwapChainOutOfDate = true;

    // The swap chain no longer matches the window (e.g. it was resized or minimized, and the client hasn't updated
    // the display resolution yet) or the vsync setting, so recreate it at the window's size
    if (m_bSwapChainOutOfDate && !RecreateOutOfDateSwapChain())
        return false;

    for (unsigned int attempt = 0; attempt < 2 && !m_bImageAcquired; attempt++)
    {
        const VkResult result = m_pVk->vkAcquireNextImageKHR(m_Device, m_SwapChain, UINT64_MAX,
            m_arrAcquireSemaphores[m_nAcquireSemaphoreIndex], VK_NULL_HANDLE, &m_nImageIndex);

        if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
        {
            m_bImageAcquired = true;
        }
        else if (result == VK_ERROR_OUT_OF_DATE_KHR)
        {
            if (!RecreateOutOfDateSwapChain())
                return false;
        }
        else if (result == VK_ERROR_DEVICE_LOST)
        {
            OnDeviceLost("vkAcquireNextImageKHR");
            return false;
        }
        else
        {
            S3D_DBGPRINT("Error: vkAcquireNextImageKHR failed (VkResult %d)\n", result);
            return false;
        }
    }

    return m_bImageAcquired;
}

void RendererNVRHIVulkan::OnFrameSubmitting()
{
    // The frame's command list renders to the acquired image: it waits for the image to be available, and signals
    // the semaphore which presentation waits for (NVRHI attaches both to its next submission)
    if (m_bImageAcquired)
    {
        m_pVulkanDevice->queueWaitForSemaphore(nvrhi::CommandQueue::Graphics, m_arrAcquireSemaphores[m_nAcquireSemaphoreIndex], 0);
        m_pVulkanDevice->queueSignalSemaphore(nvrhi::CommandQueue::Graphics, m_arrPresentSemaphores[m_nImageIndex], 0);
    }
}

void RendererNVRHIVulkan::SwapBuffers()
{
    assert(GetDeviceState() == DS_PRESENTING);
    if (GetDeviceState() != DS_PRESENTING)
        return;

    if (m_bImageAcquired)
    {
        VkPresentInfoKHR presentInfo = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &m_arrPresentSemaphores[m_nImageIndex];
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &m_SwapChain;
        presentInfo.pImageIndices = &m_nImageIndex;

        VkResult result = VK_SUCCESS;
        {
            // The queue must be externally synchronized (see m_tUploadMutex)
            const std::lock_guard<std::recursive_mutex> lock(m_tUploadMutex);
            result = m_pVk->vkQueuePresentKHR(m_GraphicsQueue, &presentInfo);
        }

        if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
            m_bSwapChainOutOfDate = true; // Recreated by WaitForBackBuffer()
        else if (result == VK_ERROR_DEVICE_LOST)
            OnDeviceLost("vkQueuePresentKHR"); // Recreated by BeginFrame()
        else if (result != VK_SUCCESS)
            S3D_DBGPRINT("Warning: vkQueuePresentKHR failed (VkResult %d)\n", result);

        m_bImageAcquired = false;
        m_nAcquireSemaphoreIndex = (m_nAcquireSemaphoreIndex + 1) % (unsigned int)m_arrAcquireSemaphores.size();

        // Frame pacing (see WaitForBackBuffer())
        m_FramesInFlight.push(GetLastFrameSubmissionID());
    }

    // Release resources which are no longer referenced by in-flight command lists
    RunGarbageCollection();

    Renderer::SwapBuffers();
}

////////////////////////////////////////
// Device caps

void RendererNVRHIVulkan::CheckDeviceCaps()
{
    RendererNVRHI::CheckDeviceCaps();

    // Display modes of the primary display (used by the client for the fullscreen resolution/refresh rate lists).
    // Vulkan doesn't enumerate the display modes of desktop monitors, so they come from the platform.
    std::vector<VulkanPlatformNVRHI::DisplayMode> modes;
    m_pPlatform->GetDisplayModes(modes);
    assert(!modes.empty()); // The client requires at least one display mode
    for (const VulkanPlatformNVRHI::DisplayMode& mode : modes)
    {
        DeviceCaps::SupportedScreenFormat sf;
        sf.nWidth = mode.nWidth;
        sf.nHeight = mode.nHeight;
        sf.nRefreshRate = mode.nRefreshRate;
        sf.ePixelFormat = GetBackBufferFormat();
        m_tDeviceCaps.arrSupportedScreenFormats.push_back(sf);
    }

    VkPhysicalDeviceProperties props = {};
    m_pVk->vkGetPhysicalDeviceProperties(m_PhysicalDevice, &props);
    m_tDeviceCaps.nNumSimultaneousRTs = Math::Min(props.limits.maxColorAttachments, (uint32_t)nvrhi::c_MaxRenderTargets);
}

const unsigned int RendererNVRHIVulkan::QueryFormatSupport(const nvrhi::Format format) const
{
    const VkFormat vkFormat = nvrhi::vulkan::convertFormat(format);
    if (vkFormat == VK_FORMAT_UNDEFINED)
        return 0;

    VkFormatProperties props = {};
    m_pVk->vkGetPhysicalDeviceFormatProperties(m_PhysicalDevice, vkFormat, &props);
    const VkFormatFeatureFlags features = props.optimalTilingFeatures;

    unsigned int flags = 0;
    if (features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)
        flags |= FS_SHADER_SAMPLE;
    if (features & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)
        flags |= FS_RENDER_TARGET;
    if (features & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
        flags |= FS_DEPTH_STENCIL;

    // Supported texture types, for the usage that the format supports
    VkImageUsageFlags usage = 0;
    if (flags & FS_SHADER_SAMPLE)
        usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (flags & FS_RENDER_TARGET)
        usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (flags & FS_DEPTH_STENCIL)
        usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if (!usage)
        return 0;

    struct { VkImageType type; VkImageCreateFlags createFlags; unsigned int flag; } const types[] =
    {
        { VK_IMAGE_TYPE_1D, 0, FS_TEXTURE1D },
        { VK_IMAGE_TYPE_2D, 0, FS_TEXTURE2D },
        { VK_IMAGE_TYPE_3D, 0, FS_TEXTURE3D },
        { VK_IMAGE_TYPE_2D, VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT, FS_TEXTURECUBE },
    };
    for (const auto& t : types)
    {
        // Render target and depth-stencil support is only needed for 2D textures (see RendererNVRHI::CheckDeviceCaps())
        const VkImageUsageFlags typeUsage = t.flag == FS_TEXTURE2D ? usage : (usage & VK_IMAGE_USAGE_SAMPLED_BIT);
        VkImageFormatProperties imageProps = {};
        if (typeUsage && m_pVk->vkGetPhysicalDeviceImageFormatProperties(m_PhysicalDevice, vkFormat, t.type,
            VK_IMAGE_TILING_OPTIMAL, typeUsage, t.createFlags, &imageProps) == VK_SUCCESS)
            flags |= t.flag;
    }

    return flags;
}

#endif // ENABLE_NVRHI_VULKAN
