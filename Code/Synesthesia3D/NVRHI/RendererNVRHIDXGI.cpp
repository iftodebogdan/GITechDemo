/**
 * @file        RendererNVRHIDXGI.cpp
 *
 * @note        This file is part of the "Synesthesia3D" graphics engine
 *
 * @copyright   Copyright (C) Iftode Bogdan-Marius <iftode.bogdan@gmail.com>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * @copyright
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * @copyright
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "stdafx.h"

#include "RendererNVRHIDXGI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI_D3D11 || ENABLE_NVRHI_D3D12

#include <algorithm>
#include <unordered_set>

#pragma comment(lib, "dxgi.lib")

#if _DEBUG
#include <dxgidebug.h>
#pragma comment(lib, "dxguid.lib")
#endif

#include "MappingsNVRHI.h"

namespace std {
    template<>
    struct hash<DeviceCaps::SupportedScreenFormat> {
        const size_t operator()(const DeviceCaps::SupportedScreenFormat& c) const
        {
            return std::hash<unsigned int>()(c.nWidth)
                ^ std::hash<unsigned int>()(c.nHeight)
                ^ std::hash<unsigned int>()(c.nRefreshRate)
                ^ std::hash<PixelFormat>()(c.ePixelFormat);
        }
    };

    template<>
    struct equal_to<DeviceCaps::SupportedScreenFormat> {
        const bool operator()(const DeviceCaps::SupportedScreenFormat& a, const DeviceCaps::SupportedScreenFormat& b) const
        {
            return a.nWidth == b.nWidth
                && a.nHeight == b.nHeight
                && a.nRefreshRate == b.nRefreshRate
                && a.ePixelFormat == b.ePixelFormat;
        }
    };
}

RendererNVRHIDXGI::RendererNVRHIDXGI()
{
    if (!CreateFactory())
    {
        S3D_DBGPRINT("ERROR in CreateDXGIFactory2.\n"
            "For more info, get log from debug D3D runtime: (1) Install DX SDK, and enable Debug D3D from DX Control Panel Utility. (2) Install and start DbgView. (3) Try running the program again.\n");
        assert(false);
    }
}

RendererNVRHIDXGI::~RendererNVRHIDXGI()
{
    // The device and swap chain have been destroyed by the derived class (see the header)
    assert(!m_pDevice && !m_SwapChain);

    m_DxgiAdapter = nullptr;
    m_DxgiFactory2 = nullptr;

#if _DEBUG
    nvrhi::RefCountPtr<IDXGIDebug> pDebug;
    DXGIGetDebugInterface1(0, IID_PPV_ARGS(&pDebug));

    if (pDebug)
    {
        DXGI_DEBUG_RLO_FLAGS flags = (DXGI_DEBUG_RLO_FLAGS)(DXGI_DEBUG_RLO_IGNORE_INTERNAL | DXGI_DEBUG_RLO_SUMMARY | DXGI_DEBUG_RLO_DETAIL);
        HRESULT hr = pDebug->ReportLiveObjects(DXGI_DEBUG_ALL, flags);
        if (FAILED(hr))
        {
            S3D_VALIDATE_HRESULT(hr);
            S3D_DBGPRINT("ReportLiveObjects failed, HRESULT = 0x%08x", hr);
        }
    }
#endif
}

const bool RendererNVRHIDXGI::CreateFactory()
{
    m_DxgiFactory2 = nullptr;

    const HRESULT hr = CreateDXGIFactory2(
#if _DEBUG
        DXGI_CREATE_FACTORY_DEBUG,
#else
        0,
#endif
        IID_PPV_ARGS(&m_DxgiFactory2));

    S3D_VALIDATE_HRESULT(hr);
    return SUCCEEDED(hr);
}

void RendererNVRHIDXGI::SwapBuffers()
{
    assert(GetDeviceState() == DS_PRESENTING);
    if (GetDeviceState() != DS_PRESENTING)
        return;

    const UINT backBufferHandleIndex = GetCurrentBackBufferHandleIndex();

    UINT presentFlags = 0;
    // Tearing is only allowed in windowed mode (i.e. it's an error in exclusive fullscreen mode)
    if (!GetVSyncStatus() && m_TearingSupported && !IsSwapChainFullscreen())
        presentFlags |= DXGI_PRESENT_ALLOW_TEARING;

    HRESULT hr = m_SwapChain->Present(GetVSyncStatus() ? 1 : 0, presentFlags);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        S3D_DBGPRINT("Warning: IDXGISwapChain::Present() failed with HRESULT 0x%08x (device removed)\n", hr); // Handled in BeginFrame()
    else
        S3D_VALIDATE_HRESULT(hr);

    OnPresented(backBufferHandleIndex);

    // Release resources which are no longer referenced by in-flight command lists
    m_pDevice->runGarbageCollection();

    Renderer::SwapBuffers();
}

const bool RendererNVRHIDXGI::IsDeviceLost() const
{
    return m_bDeviceRecreationPending || FAILED(GetDeviceRemovedReason());
}

const bool RendererNVRHIDXGI::RecreateDevice()
{
    // Stays set until recreation succeeds, so that a failed attempt is retried (instead of rendering without a device)
    m_bDeviceRecreationPending = true;

    const HRESULT reason = GetDeviceRemovedReason();
    S3D_DBGPRINT("Warning: the %s device was removed (reason: 0x%08x), recreating it\n", GetAPIName(), reason);
    (void)reason;

    // Release everything created with the removed device (CPU side copies of the resources are kept)
    ReleaseGPUResources();
    DestroyDeviceAndSwapchain();

    // The adapters may have changed (e.g. driver update), in which case the DXGI factory needs to be recreated
    if (!m_DxgiFactory2 || !m_DxgiFactory2->IsCurrent())
    {
        if (!CreateFactory())
        {
            S3D_DBGPRINT("Error: CreateDXGIFactory2 failed\n");
            return false;
        }
    }

    if (!CreateDevice() || !m_pDevice)
    {
        S3D_DBGPRINT("Error: recreating the %s device failed\n", GetAPIName());
        return false;
    }

    if (!CreateSwapChain(m_hWnd))
    {
        S3D_DBGPRINT("Error: recreating the swap chain failed\n");
        return false;
    }

    // Recreate the GPU objects of all resources. Exclusive fullscreen mode, if requested, is restored by BeginFrame().
    RecreateGPUResources();

    m_bDeviceRecreationPending = false;
    S3D_DBGPRINT("Info: the %s device was recreated\n", GetAPIName());
    return true;
}

nvrhi::IFramebuffer* const RendererNVRHIDXGI::GetBackBufferFramebuffer(const bool srgb) const
{
    if (!m_SwapChain || m_SwapChainFramebuffers.empty())
        return nullptr;

    const UINT index = GetCurrentBackBufferHandleIndex();
    return m_SwapChainFramebuffers[index * 2 + (srgb ? 1 : 0)];
}

const Vec2i RendererNVRHIDXGI::GetBackBufferSize() const
{
    return Vec2i(m_SwapChainDesc.Width, m_SwapChainDesc.Height);
}

nvrhi::RefCountPtr<IDXGIOutput> RendererNVRHIDXGI::GetPrimaryOutput() const
{
    // The primary display is the one containing the origin of the desktop
    const POINT origin = { 0, 0 };
    const HMONITOR primaryMonitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);

    // Look for it on the adapter in use first. The adapter in use may not have any monitors connected
    // (e.g. the discrete GPU of a hybrid graphics laptop), in which case DXGI presents through another adapter.
    std::vector<nvrhi::RefCountPtr<IDXGIAdapter>> adapters;
    if (m_DxgiAdapter)
        adapters.push_back(m_DxgiAdapter);

    nvrhi::RefCountPtr<IDXGIAdapter> adapter;
    for (UINT adapterIdx = 0; SUCCEEDED(m_DxgiFactory2->EnumAdapters(adapterIdx, &adapter)); adapterIdx++, adapter = nullptr)
        adapters.push_back(adapter);

    for (const nvrhi::RefCountPtr<IDXGIAdapter>& candidate : adapters)
    {
        nvrhi::RefCountPtr<IDXGIOutput> output;
        for (UINT outputIdx = 0; SUCCEEDED(candidate->EnumOutputs(outputIdx, &output)); outputIdx++, output = nullptr)
        {
            DXGI_OUTPUT_DESC desc = {};
            if (SUCCEEDED(output->GetDesc(&desc)) && desc.Monitor == primaryMonitor)
                return output;
        }
    }

    return nullptr;
}

const bool RendererNVRHIDXGI::IsSwapChainFullscreen() const
{
    BOOL fullscreen = FALSE;
    if (m_SwapChain && SUCCEEDED(m_SwapChain->GetFullscreenState(&fullscreen, nullptr)))
        return fullscreen != FALSE;
    return false;
}

const bool RendererNVRHIDXGI::IsFullscreenLost() const
{
    // DXGI automatically leaves exclusive fullscreen mode when the application loses focus (e.g. alt-tab)
    return IsFullscreen() && !IsSwapChainFullscreen();
}

const bool RendererNVRHIDXGI::CanEnterFullscreen() const
{
    // DXGI only allows entering exclusive fullscreen mode while the window is in the foreground
    return m_hWnd && GetForegroundWindow() == m_hWnd && !IsIconic(m_hWnd);
}

const bool RendererNVRHIDXGI::ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate)
{
    // ResizeBuffers() requires all references to the back buffers to be released
    ReleaseRenderTargets();

    HRESULT hr = S_OK;
    UINT width = size[0];
    UINT height = size[1];

    if (fullscreen)
    {
        // Like D3D9 (D3DADAPTER_DEFAULT), exclusive fullscreen mode uses the primary display, whose display modes
        // are the ones reported in the device caps (see CheckDeviceCaps())
        nvrhi::RefCountPtr<IDXGIOutput> output = GetPrimaryOutput();
        if (!output)
            m_SwapChain->GetContainingOutput(&output);

        // Find the display mode matching the requested size and refresh rate
        DXGI_MODE_DESC requestedMode = {};
        requestedMode.Width = width;
        requestedMode.Height = height;
        requestedMode.RefreshRate.Numerator = refreshRate;
        requestedMode.RefreshRate.Denominator = refreshRate ? 1 : 0;
        requestedMode.Format = m_SwapChainDesc.Format;

        // NB: D3D12 devices aren't DXGI devices, so no device is passed (which requires the format to be specified)
        DXGI_MODE_DESC mode = requestedMode;
        if (!output || FAILED(output->FindClosestMatchingMode(&requestedMode, &mode, nullptr)))
            mode = requestedMode;

        S3D_DBGPRINT("Info: requested fullscreen mode %ux%u@%uHz, closest match %ux%u@%u/%uHz\n",
            requestedMode.Width, requestedMode.Height, refreshRate,
            mode.Width, mode.Height, mode.RefreshRate.Numerator, mode.RefreshRate.Denominator);

        // Enter exclusive fullscreen mode first, then switch the display mode. NB: resizing the target before entering
        // fullscreen mode would also resize the window, and DXGI restores the window's pre-fullscreen size when leaving
        // fullscreen mode. The back buffers are resized afterwards (see DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH).
        if (!IsSwapChainFullscreen())
            hr = m_SwapChain->SetFullscreenState(TRUE, output);
        if (SUCCEEDED(hr))
            hr = m_SwapChain->ResizeTarget(&mode);

        if (SUCCEEDED(hr))
        {
            width = mode.Width;
            height = mode.Height;
        }
        else
        {
            // E.g. DXGI_ERROR_NOT_CURRENTLY_AVAILABLE if the application isn't in the foreground.
            // BeginFrame() will try again once it is (see IsFullscreenLost()).
            S3D_DBGPRINT("Warning: entering exclusive fullscreen mode failed with HRESULT 0x%08x\n", hr);
        }
    }
    else if (IsSwapChainFullscreen())
    {
        hr = m_SwapChain->SetFullscreenState(FALSE, nullptr);
        if (FAILED(hr))
            S3D_DBGPRINT("Warning: leaving exclusive fullscreen mode failed with HRESULT 0x%08x\n", hr);
    }

    // When entering fullscreen mode fails, keep the current back buffer size (the window may be in any state)
    HRESULT resizeHr = E_FAIL;
    if (SUCCEEDED(hr) || !fullscreen)
    {
        resizeHr = m_SwapChain->ResizeBuffers(
            m_SwapChainDesc.BufferCount,
            width,
            height,
            m_SwapChainDesc.Format,
            m_SwapChainDesc.Flags);

        // Resizing can fail (e.g. while the window is being destroyed), in which case the swap chain keeps its
        // current buffers, so recreate the back buffer handles at the old size in order to keep rendering.
        if (SUCCEEDED(resizeHr))
        {
            m_SwapChainDesc.Width = width;
            m_SwapChainDesc.Height = height;
        }
        else
        {
            S3D_DBGPRINT("Warning: IDXGISwapChain::ResizeBuffers() failed with HRESULT 0x%08x\n", resizeHr);
        }
    }

    const bool backBuffersCreated = CreateRenderTargets();

    S3D_DBGPRINT("Info: display mode %ux%u, %s (requested %dx%d, %s, %uHz)\n",
        m_SwapChainDesc.Width, m_SwapChainDesc.Height, IsSwapChainFullscreen() ? "fullscreen" : "windowed",
        size[0], size[1], fullscreen ? "fullscreen" : "windowed", refreshRate);

    return SUCCEEDED(hr) && SUCCEEDED(resizeHr) && backBuffersCreated;
}

void RendererNVRHIDXGI::SelectAdapter()
{
    m_DxgiAdapter = nullptr;

    std::vector<nvrhi::RefCountPtr<IDXGIAdapter1>> candidates;

    // Prefer the high performance GPU (e.g. the discrete GPU on hybrid graphics systems)
    nvrhi::RefCountPtr<IDXGIFactory6> pDxgiFactory6;
    if (SUCCEEDED(m_DxgiFactory2->QueryInterface(IID_PPV_ARGS(&pDxgiFactory6))))
    {
        nvrhi::RefCountPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; SUCCEEDED(pDxgiFactory6->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter))); i++)
        {
            candidates.push_back(adapter);
            adapter = nullptr;
        }
    }
    else
    {
        // Older DXGI: sort adapters by the amount of dedicated video memory
        nvrhi::RefCountPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; SUCCEEDED(m_DxgiFactory2->EnumAdapters1(i, &adapter)); i++)
        {
            candidates.push_back(adapter);
            adapter = nullptr;
        }

        std::stable_sort(candidates.begin(), candidates.end(),
            [](const nvrhi::RefCountPtr<IDXGIAdapter1>& a, const nvrhi::RefCountPtr<IDXGIAdapter1>& b)
            {
                DXGI_ADAPTER_DESC1 descA, descB;
                a->GetDesc1(&descA);
                b->GetDesc1(&descB);
                return descA.DedicatedVideoMemory > descB.DedicatedVideoMemory;
            });
    }

    // Pick the first hardware adapter which supports the graphics API
    for (const nvrhi::RefCountPtr<IDXGIAdapter1>& adapter : candidates)
    {
        DXGI_ADAPTER_DESC1 desc;
        if (FAILED(adapter->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            continue;

        if (IsAdapterSupported(adapter))
        {
            m_DxgiAdapter = nvrhi::RefCountPtr<IDXGIAdapter>(adapter.Get());

            char adapterName[128];
            WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapterName, sizeof(adapterName), nullptr, nullptr);
            S3D_DBGPRINT("Info: Using adapter \"%s\" (%llu MB dedicated video memory)\n", adapterName, (unsigned long long)(desc.DedicatedVideoMemory >> 20));
            (void)adapterName;
            return;
        }
    }

    S3D_DBGPRINT("Error: Cannot find any DXGI adapter supporting %s.\n", GetAPIName());
}

const bool RendererNVRHIDXGI::CreateSwapChain(void* hWnd)
{
    // The client resizes the back buffers through SetDisplayResolution(), so start with the size of the window
    RECT clientRect = {};
    GetClientRect((HWND)hWnd, &clientRect);
    const UINT width = clientRect.right - clientRect.left;
    const UINT height = clientRect.bottom - clientRect.top;

    ZeroMemory(&m_SwapChainDesc, sizeof(m_SwapChainDesc));
    m_SwapChainDesc.Width = width > 0 ? width : 1280;
    m_SwapChainDesc.Height = height > 0 ? height : 720;
    m_SwapChainDesc.SampleDesc.Count = 1;
    m_SwapChainDesc.SampleDesc.Quality = 0;
    m_SwapChainDesc.BufferUsage = DXGI_USAGE_SHADER_INPUT | DXGI_USAGE_RENDER_TARGET_OUTPUT;
    m_SwapChainDesc.BufferCount = 3;
    m_SwapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    // In exclusive fullscreen mode, resizing the back buffers also switches the display mode (see ApplyDisplayMode())
    m_SwapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | GetAdditionalSwapChainFlags();

    m_SwapChainDesc.Format = ConvertFormat(SwapChainFormat);

    nvrhi::RefCountPtr<IDXGIFactory5> pDxgiFactory5;
    if (SUCCEEDED(m_DxgiFactory2->QueryInterface(IID_PPV_ARGS(&pDxgiFactory5))))
    {
        BOOL supported = 0;
        if (SUCCEEDED(pDxgiFactory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &supported, sizeof(supported))))
            m_TearingSupported = (supported != 0);
    }

    if (m_TearingSupported)
    {
        m_SwapChainDesc.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    }

    m_FullScreenDesc = {};
    m_FullScreenDesc.RefreshRate.Numerator = 60;
    m_FullScreenDesc.RefreshRate.Denominator = 1;
    m_FullScreenDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE;
    m_FullScreenDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
    m_FullScreenDesc.Windowed = true;

    nvrhi::RefCountPtr<IDXGISwapChain1> pSwapChain1;
    HRESULT hr = m_DxgiFactory2->CreateSwapChainForHwnd(GetSwapChainDevice(), (HWND)hWnd, &m_SwapChainDesc, &m_FullScreenDesc, nullptr, &pSwapChain1);
    S3D_VALIDATE_HRESULT(hr);
    if (FAILED(hr))
        return false;

    hr = pSwapChain1->QueryInterface(IID_PPV_ARGS(&m_SwapChain));
    S3D_VALIDATE_HRESULT(hr);
    if (FAILED(hr))
        return false;

    if (!CreateRenderTargets())
        return false;

    OnSwapChainCreated();

    return true;
}

const bool RendererNVRHIDXGI::CreateRenderTargets()
{
    const UINT count = GetBackBufferHandleCount();
    m_RhiSwapChainBuffers.resize(count);
    m_SwapChainFramebuffers.resize(count * 2);

    for (UINT n = 0; n < count; n++)
    {
        nvrhi::TextureDesc textureDesc;
        textureDesc.width = m_SwapChainDesc.Width;
        textureDesc.height = m_SwapChainDesc.Height;
        textureDesc.sampleCount = m_SwapChainDesc.SampleDesc.Count;
        textureDesc.sampleQuality = m_SwapChainDesc.SampleDesc.Quality;
        textureDesc.format = SwapChainFormat;
        textureDesc.debugName = "SwapChainBuffer";
        textureDesc.isRenderTarget = true;
        textureDesc.isUAV = false;
        textureDesc.initialState = nvrhi::ResourceStates::Present;
        textureDesc.keepInitialState = true;

        m_RhiSwapChainBuffers[n] = CreateBackBufferHandle(n, textureDesc);
        if (!m_RhiSwapChainBuffers[n])
        {
            m_SwapChainFramebuffers.clear();
            m_RhiSwapChainBuffers.clear();
            ReleaseNativeBackBuffers();
            return false;
        }

        // Linear and sRGB framebuffers (the back buffer has no depth buffer)
        for (unsigned int srgb = 0; srgb < 2; srgb++)
        {
            nvrhi::FramebufferDesc fbDesc;
            fbDesc.addColorAttachment(
                nvrhi::FramebufferAttachment()
                .setTexture(m_RhiSwapChainBuffers[n])
                .setFormat(srgb ? GetSRGBFormatNVRHI(SwapChainFormat) : SwapChainFormat)
            );
            m_SwapChainFramebuffers[n * 2 + srgb] = m_pDevice->createFramebuffer(fbDesc);
            assert(m_SwapChainFramebuffers[n * 2 + srgb]);
        }
    }

    return true;
}

void RendererNVRHIDXGI::ReleaseRenderTargets()
{
    if (m_pDevice)
    {
        // Make sure that all frames have finished rendering. NB: a removed device has no work left to wait for
        // (and NVRHI's D3D11 waitForIdle() asserts on removed devices).
        if (!IsDeviceLost())
            m_pDevice->waitForIdle();

        // Release all in-flight references to the render targets
        m_pDevice->runGarbageCollection();
    }

    // NVRHI's waitForIdle() only waits for the command lists it submitted, not for Present() calls which came after them
    DrainGPU();

    // Release the old buffers because ResizeBuffers requires that
    m_SwapChainFramebuffers.clear();
    m_RhiSwapChainBuffers.clear();
    ReleaseNativeBackBuffers();
}

void RendererNVRHIDXGI::DestroyDeviceAndSwapchain()
{
    ReleaseRenderTargets();

    m_pDevice = nullptr;

    if (m_SwapChain)
    {
        OnSwapChainDestroying();
        m_SwapChain->SetFullscreenState(false, nullptr);
    }

    m_SwapChain = nullptr;

    DestroyDevice();
}

void RendererNVRHIDXGI::CheckDeviceCaps()
{
    RendererNVRHI::CheckDeviceCaps();

    // Supported display modes (used by the client for the fullscreen resolution/refresh rate lists)
    std::unordered_set<DeviceCaps::SupportedScreenFormat> uniqueScreenFormats;

    // Like D3D9 (D3DADAPTER_DEFAULT), only the display modes of the primary display are reported, since that's where
    // exclusive fullscreen mode is used (see ApplyDisplayMode()). The client builds its resolution list out of these,
    // so the modes of other monitors (e.g. a portrait monitor's 1440x2560) would end up being applied to the primary one.
    nvrhi::RefCountPtr<IDXGIOutput> primaryOutput = GetPrimaryOutput();
    if (primaryOutput)
    {
        // Only report modes for the back buffer format (the client filters them by GetBackBufferFormat())
        const DXGI_FORMAT fmt = ConvertFormat(SwapChainFormat);
        UINT numModes = 0;
        HRESULT hr = primaryOutput->GetDisplayModeList(fmt, 0, &numModes, nullptr);

        std::vector<DXGI_MODE_DESC> modeDescs(numModes);
        if (SUCCEEDED(hr) && numModes > 0)
            hr = primaryOutput->GetDisplayModeList(fmt, 0, &numModes, modeDescs.data());

        if (SUCCEEDED(hr))
        {
            for (UINT i = 0; i < numModes; i++)
            {
                const DXGI_MODE_DESC& modeDesc = modeDescs[i];

                DeviceCaps::SupportedScreenFormat sf;
                sf.nWidth = modeDesc.Width;
                sf.nHeight = modeDesc.Height;
                // Round to the nearest integer (e.g. 59.94Hz is reported as 60Hz), see ApplyDisplayMode()
                sf.nRefreshRate = modeDesc.RefreshRate.Denominator ?
                    (modeDesc.RefreshRate.Numerator + modeDesc.RefreshRate.Denominator / 2) / modeDesc.RefreshRate.Denominator : 0;
                sf.ePixelFormat = GetBackBufferFormat();
                uniqueScreenFormats.insert(sf);
            }
        }

        S3D_DBGPRINT("Info: primary display: %u display modes, %u unique\n", numModes, (unsigned int)uniqueScreenFormats.size());
    }

    m_tDeviceCaps.arrSupportedScreenFormats.insert(
        m_tDeviceCaps.arrSupportedScreenFormats.end(),
        uniqueScreenFormats.begin(),
        uniqueScreenFormats.end()
    );

    // The client requires at least one display mode (e.g. no outputs are enumerated over some remote desktop sessions)
    if (m_tDeviceCaps.arrSupportedScreenFormats.empty())
    {
        DeviceCaps::SupportedScreenFormat sf;
        sf.nWidth = GetSystemMetrics(SM_CXSCREEN);
        sf.nHeight = GetSystemMetrics(SM_CYSCREEN);
        sf.nRefreshRate = 60;
        sf.ePixelFormat = GetBackBufferFormat();
        m_tDeviceCaps.arrSupportedScreenFormats.push_back(sf);
    }

    // D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT / D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT
    m_tDeviceCaps.nNumSimultaneousRTs = 8;

    // Verify supported texture formats
    const unsigned int arrTextureTypeMap[] = {
        FS_TEXTURE2D,   // TT_1D (created as 2D textures, see TextureTypeNVRHI)
        FS_TEXTURE2D,   // TT_2D,
        FS_TEXTURE3D,   // TT_3D,
        FS_TEXTURECUBE, // TT_CUBE
    };

    // Dummy color targets (used for depth-only render targets) don't create any resources
    DeviceCaps::SupportedPixelFormat nullFormat;
    nullFormat.ePixelFormat = PF_NONE;
    nullFormat.eResourceUsage = BU_RENDERTAGET;
    nullFormat.eTextureType = TT_2D;
    m_tDeviceCaps.arrSupportedPixelFormats.push_back(nullFormat);

    for (unsigned int pf = PF_NONE + 1; pf < PF_MAX; pf++)
    {
        // There are no 24 bit formats in DXGI. Programmatically created textures will be converted to a supported format
        // by Texture::ValidatePixelFormat(), whereas textures loaded from files are expanded to 32 bit on upload.
        if (pf == PF_R8G8B8)
            continue;

        const nvrhi::Format format = PixelFormatNVRHI[pf];
        const nvrhi::FormatInfo& formatInfo = nvrhi::getFormatInfo(format);
        const bool isDepthStencil = formatInfo.hasDepth || formatInfo.hasStencil;

        // Depth-stencil textures are created typeless, so that they can be sampled
        assert(!isDepthStencil || format == nvrhi::Format::D24S8);
        const unsigned int sampleSupport = QueryFormatSupport(isDepthStencil ? DXGI_FORMAT_R24_UNORM_X8_TYPELESS : ConvertFormat(format));
        const unsigned int targetSupport = QueryFormatSupport(isDepthStencil ? DXGI_FORMAT_D24_UNORM_S8_UINT : ConvertFormat(format));

        for (unsigned int tt = TT_1D; tt < TT_MAX; tt++)
        {
            for (unsigned int bu = BU_STATIC; bu < BU_MAX; bu++)
            {
                bool supported = false;

                switch (bu)
                {
                case BU_STATIC:
                case BU_DYNAMIC:
                case BU_TEXTURE:
                    supported = !isDepthStencil &&
                        (sampleSupport & arrTextureTypeMap[tt]) &&
                        (sampleSupport & FS_SHADER_SAMPLE);
                    break;
                case BU_RENDERTAGET:
                    supported = !isDepthStencil &&
                        (targetSupport & arrTextureTypeMap[tt]) &&
                        (targetSupport & FS_RENDER_TARGET);
                    break;
                case BU_DEPTHSTENCIL:
                    supported = isDepthStencil && tt == TT_2D &&
                        (targetSupport & FS_DEPTH_STENCIL) &&
                        (sampleSupport & FS_SHADER_SAMPLE);
                    break;
                }

                if (supported)
                {
                    DeviceCaps::SupportedPixelFormat tf;
                    tf.ePixelFormat = (PixelFormat)pf;
                    tf.eResourceUsage = (BufferUsage)bu;
                    tf.eTextureType = (TextureType)tt;

                    m_tDeviceCaps.arrSupportedPixelFormats.push_back(tf);
                }
            }
        }
    }
}

#endif // ENABLE_NVRHI_D3D11 || ENABLE_NVRHI_D3D12
