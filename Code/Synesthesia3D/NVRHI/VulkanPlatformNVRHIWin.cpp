#include "stdafx.h"

// The Vulkan loader is loaded at runtime (see LoadVulkanLibrary()), so the functions are called through pointers
#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR

#include "VulkanPlatformNVRHIWin.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI_VULKAN

#include <algorithm>
#include <string>

namespace
{
    // The directory of the Synesthesia3D DLL (where the post-build step copies its dependencies)
    const std::wstring GetModuleDirectory()
    {
        HMODULE thisModule = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCWSTR)&GetModuleDirectory, &thisModule);

        wchar_t modulePath[MAX_PATH] = {};
        GetModuleFileNameW(thisModule, modulePath, MAX_PATH);
        const std::wstring path(modulePath);
        return path.substr(0, path.find_last_of(L"\\/") + 1);
    }
}

std::unique_ptr<VulkanPlatformNVRHI> VulkanPlatformNVRHI::Create(void* windowHandle)
{
    return std::unique_ptr<VulkanPlatformNVRHI>(new VulkanPlatformNVRHIWin((HWND)windowHandle));
}

VulkanPlatformNVRHIWin::VulkanPlatformNVRHIWin(const HWND hWnd)
    : m_hWnd(hWnd)
{
}

VulkanPlatformNVRHIWin::~VulkanPlatformNVRHIWin()
{
    if (m_hVulkanLibrary)
        FreeLibrary(m_hVulkanLibrary);
}

const bool VulkanPlatformNVRHIWin::AddValidationLayerPath()
{
    // The loader reads this when the instance is created
    const std::wstring layerPath = GetModuleDirectory() + L"VulkanLayers";
    if (GetFileAttributesW(layerPath.c_str()) == INVALID_FILE_ATTRIBUTES)
        return false;

    SetEnvironmentVariableW(L"VK_ADD_LAYER_PATH", layerPath.c_str());
    return true;
}

PFN_vkGetInstanceProcAddr VulkanPlatformNVRHIWin::LoadVulkanLibrary()
{
    if (!m_hVulkanLibrary)
        m_hVulkanLibrary = LoadLibraryW(L"vulkan-1.dll");
    if (!m_hVulkanLibrary)
    {
        S3D_DBGPRINT("Error: could not load vulkan-1.dll (no Vulkan driver installed?)\n");
        return nullptr;
    }

    return (PFN_vkGetInstanceProcAddr)GetProcAddress(m_hVulkanLibrary, "vkGetInstanceProcAddr");
}

const char* const VulkanPlatformNVRHIWin::GetSurfaceExtensionName() const
{
    return VK_KHR_WIN32_SURFACE_EXTENSION_NAME;
}

const VkResult VulkanPlatformNVRHIWin::CreateSurface(VkInstance instance, PFN_vkGetInstanceProcAddr getInstanceProcAddr, VkSurfaceKHR& surface) const
{
    const PFN_vkCreateWin32SurfaceKHR vkCreateWin32SurfaceKHR =
        (PFN_vkCreateWin32SurfaceKHR)getInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR");
    if (!vkCreateWin32SurfaceKHR)
        return VK_ERROR_EXTENSION_NOT_PRESENT;

    VkWin32SurfaceCreateInfoKHR surfaceInfo = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
    surfaceInfo.hinstance = GetModuleHandleW(nullptr);
    surfaceInfo.hwnd = m_hWnd;
    return vkCreateWin32SurfaceKHR(instance, &surfaceInfo, nullptr, &surface);
}

void VulkanPlatformNVRHIWin::GetWindowSize(unsigned int& width, unsigned int& height) const
{
    RECT clientRect = {};
    GetClientRect(m_hWnd, &clientRect);
    width = clientRect.right - clientRect.left;
    height = clientRect.bottom - clientRect.top;
}

void VulkanPlatformNVRHIWin::GetDisplayModes(std::vector<DisplayMode>& modes) const
{
    // The primary display's modes (like the DXGI backends and D3D9's D3DADAPTER_DEFAULT)
    DEVMODEW devMode = {};
    devMode.dmSize = sizeof(devMode);
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &devMode); i++)
    {
        if (devMode.dmBitsPerPel != 32)
            continue;

        const DisplayMode mode = { devMode.dmPelsWidth, devMode.dmPelsHeight, devMode.dmDisplayFrequency };
        const bool known = std::any_of(modes.begin(), modes.end(), [&mode](const DisplayMode& m)
            { return m.nWidth == mode.nWidth && m.nHeight == mode.nHeight && m.nRefreshRate == mode.nRefreshRate; });
        if (!known)
            modes.push_back(mode);
    }

    if (modes.empty())
    {
        const DisplayMode mode = { (unsigned int)GetSystemMetrics(SM_CXSCREEN), (unsigned int)GetSystemMetrics(SM_CYSCREEN), 60u };
        modes.push_back(mode);
    }
}

#endif // ENABLE_NVRHI_VULKAN
