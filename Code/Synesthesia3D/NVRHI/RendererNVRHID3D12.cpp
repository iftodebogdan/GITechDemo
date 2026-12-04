/**
 * @file        RendererNVRHID3D12.cpp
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

#include "RendererNVRHID3D12.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI_D3D12

//#define LOAD_WINPIX_GPU_CAPTURER_DLL (_PROFILE || _DEBUG)

#if LOAD_WINPIX_GPU_CAPTURER_DLL
#include <filesystem>
#include <shlobj.h>
#endif

#include <algorithm>
#include <unordered_set>

#include <nvrhi/validation.h>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d12.lib")

#if _DEBUG
#include <dxgidebug.h>
#pragma comment(lib, "dxguid.lib")
#endif

#include "MappingsNVRHI.h"

#ifdef _DEBUG
#include <DxErr.h>
#define S3D_VALIDATE_HRESULT(hr) \
        { \
            if (FAILED(hr)) { \
                S3D_DBGPRINT("Error %s %s\n", DXGetErrorString(hr), DXGetErrorDescription(hr)); \
            } \
            assert(SUCCEEDED(hr)); \
        }
#else
#define S3D_VALIDATE_HRESULT(hr) ((void)0)  
#endif

#if LOAD_WINPIX_GPU_CAPTURER_DLL
static std::wstring GetLatestWinPixGpuCapturerPath_Cpp17()
{
    LPWSTR programFilesPath = nullptr;
    SHGetKnownFolderPath(FOLDERID_ProgramFiles, KF_FLAG_DEFAULT, NULL, &programFilesPath);

    std::filesystem::path pixInstallationPath = programFilesPath;
    pixInstallationPath /= "Microsoft PIX";

    std::wstring newestVersionFound;

    for (auto const& directory_entry : std::filesystem::directory_iterator(pixInstallationPath))
    {
        if (directory_entry.is_directory())
        {
            if (newestVersionFound.empty() || newestVersionFound < directory_entry.path().filename().c_str())
            {
                newestVersionFound = directory_entry.path().filename().c_str();
            }
        }
    }

    if (newestVersionFound.empty())
    {
        S3D_DBGPRINT("Warning: Could not find WinPixGpuCapturer.dll for GPU capture.");
        return L"";
    }

    return pixInstallationPath / newestVersionFound / L"WinPixGpuCapturer.dll";
}
#endif

struct DefaultMessageCallback : public nvrhi::IMessageCallback
{
    static DefaultMessageCallback& GetInstance();

    void message(nvrhi::MessageSeverity severity, const char* messageText) override;
};

DefaultMessageCallback& DefaultMessageCallback::GetInstance()
{
    static DefaultMessageCallback Instance;
    return Instance;
}

void DefaultMessageCallback::message(nvrhi::MessageSeverity severity, const char* messageText)
{
    std::string severityString;

    switch (severity)
    {
    case nvrhi::MessageSeverity::Info:
        severityString = "Info";
        break;
    case nvrhi::MessageSeverity::Warning:
        severityString = "Warning";
        break;
    case nvrhi::MessageSeverity::Error:
        severityString = "Error";
        break;
    case nvrhi::MessageSeverity::Fatal:
        severityString = "Fatal";
        break;
    }

    S3D_DBGPRINT("%s: %s\n", severityString.c_str(), messageText);

    assert(severity == nvrhi::MessageSeverity::Info || severity == nvrhi::MessageSeverity::Warning);
}

// The swap chain is created with a UNORM format, and sRGB writes (see RenderState::SetSRGBWriteEnabled())
// are done through sRGB render target views, which flip model swap chains allow.
const nvrhi::Format SwapChainFormat = nvrhi::Format::RGBA8_UNORM;

/**
 * @brief   GPU timestamp queries implemented with a D3D12 timestamp query heap.
 *
 * @details Timestamps are written into the NVRHI command list's native D3D12 command list (EndQuery() and
 *          ResolveQueryData() don't affect NVRHI's state tracking), resolved into a persistently mapped readback
 *          buffer and a fence, signalled after each frame's submission, tells when the results are available.
 */
class GPUTimestampQueriesD3D12 : public GPUTimestampQueriesNVRHI
{
public:
    GPUTimestampQueriesD3D12(ID3D12Device* const device, ID3D12CommandQueue* const queue)
        : m_pQueue(queue)
        , m_pMappedTimestamps(nullptr)
        , m_nFrequency(0)
    {
        D3D12_QUERY_HEAP_DESC heapDesc = {};
        heapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
        heapDesc.Count = TIMESTAMP_COUNT;
        if (FAILED(device->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&m_pQueryHeap))))
            return;
        m_pQueryHeap->SetName(L"Profiler Timestamp Query Heap");

        D3D12_HEAP_PROPERTIES heapProps = {};
        heapProps.Type = D3D12_HEAP_TYPE_READBACK;

        D3D12_RESOURCE_DESC bufferDesc = {};
        bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bufferDesc.Width = TIMESTAMP_COUNT * sizeof(UINT64);
        bufferDesc.Height = 1;
        bufferDesc.DepthOrArraySize = 1;
        bufferDesc.MipLevels = 1;
        bufferDesc.SampleDesc.Count = 1;
        bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        if (FAILED(device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &bufferDesc,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_pReadbackBuffer))))
            return;
        m_pReadbackBuffer->SetName(L"Profiler Timestamp Readback Buffer");

        // Readback buffers can remain mapped while the GPU writes to them
        void* mapped = nullptr;
        const D3D12_RANGE readRange = { 0, (SIZE_T)bufferDesc.Width };
        if (FAILED(m_pReadbackBuffer->Map(0, &readRange, &mapped)))
            return;
        m_pMappedTimestamps = (const UINT64*)mapped;

        if (FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_pFence))))
            return;
        m_pFence->SetName(L"Profiler Timestamp Fence");

        if (FAILED(m_pQueue->GetTimestampFrequency(&m_nFrequency)))
            m_nFrequency = 0;
    }

    ~GPUTimestampQueriesD3D12()
    {
        if (m_pReadbackBuffer && m_pMappedTimestamps)
        {
            const D3D12_RANGE writtenRange = { 0, 0 };
            m_pReadbackBuffer->Unmap(0, &writtenRange);
        }
    }

    const bool IsValid() const { return m_pQueryHeap && m_pReadbackBuffer && m_pMappedTimestamps && m_pFence && m_nFrequency; }

    const unsigned int GetFrameSlotCount() const override { return FRAME_SLOT_COUNT; }
    const unsigned int GetTimestampsPerFrameSlot() const override { return TIMESTAMPS_PER_FRAME_SLOT; }

    void WriteTimestamp(nvrhi::ICommandList* const commandList, const unsigned int frameSlot, const unsigned int timestamp) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT && timestamp < TIMESTAMPS_PER_FRAME_SLOT);
        ID3D12GraphicsCommandList* const nativeCommandList = commandList->getNativeObject(nvrhi::ObjectTypes::D3D12_GraphicsCommandList);
        if (nativeCommandList)
            nativeCommandList->EndQuery(m_pQueryHeap, D3D12_QUERY_TYPE_TIMESTAMP, frameSlot * TIMESTAMPS_PER_FRAME_SLOT + timestamp);
    }

    void Resolve(nvrhi::ICommandList* const commandList, const unsigned int frameSlot, const unsigned int timestampCount) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT && timestampCount <= TIMESTAMPS_PER_FRAME_SLOT);
        ID3D12GraphicsCommandList* const nativeCommandList = commandList->getNativeObject(nvrhi::ObjectTypes::D3D12_GraphicsCommandList);
        if (nativeCommandList && timestampCount > 0)
        {
            const UINT first = frameSlot * TIMESTAMPS_PER_FRAME_SLOT;
            nativeCommandList->ResolveQueryData(m_pQueryHeap, D3D12_QUERY_TYPE_TIMESTAMP, first, timestampCount, m_pReadbackBuffer, first * sizeof(UINT64));
        }
    }

    void SignalFrameSubmitted(const unsigned long long frameIndex) override
    {
        m_pQueue->Signal(m_pFence, frameIndex);
    }

    const bool IsFrameComplete(const unsigned long long frameIndex) const override
    {
        return m_pFence->GetCompletedValue() >= frameIndex;
    }

    const unsigned long long* const GetTimestamps(const unsigned int frameSlot) const override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        return m_pMappedTimestamps + frameSlot * TIMESTAMPS_PER_FRAME_SLOT;
    }

    const unsigned long long GetFrequency() const override
    {
        return m_nFrequency;
    }

private:
    // More frame slots than back buffers, so that results are always available before a slot is reused
    enum { FRAME_SLOT_COUNT = 4 };
    enum { TIMESTAMPS_PER_FRAME_SLOT = 512 };
    enum { TIMESTAMP_COUNT = FRAME_SLOT_COUNT * TIMESTAMPS_PER_FRAME_SLOT };

    nvrhi::RefCountPtr<ID3D12CommandQueue>  m_pQueue;
    nvrhi::RefCountPtr<ID3D12QueryHeap>     m_pQueryHeap;
    nvrhi::RefCountPtr<ID3D12Resource>      m_pReadbackBuffer;
    nvrhi::RefCountPtr<ID3D12Fence>         m_pFence;
    const UINT64*                           m_pMappedTimestamps;
    UINT64                                  m_nFrequency;
};

RendererNVRHID3D12::RendererNVRHID3D12()
{
    m_eAPI = API_NVRHI_D3D12;

    if (!m_DxgiFactory2)
    {
        HRESULT hres = CreateDXGIFactory2(
#if _DEBUG
            DXGI_CREATE_FACTORY_DEBUG,
#else
            0,
#endif
            IID_PPV_ARGS(&m_DxgiFactory2)
        );

        if (hres != S_OK)
        {
            S3D_VALIDATE_HRESULT(hres);
            S3D_DBGPRINT("ERROR in CreateDXGIFactory2.\n"
                "For more info, get log from debug D3D runtime: (1) Install DX SDK, and enable Debug D3D from DX Control Panel Utility. (2) Install and start DbgView. (3) Try running the program again.\n");
            assert(false);
        }
    }
}

RendererNVRHID3D12::~RendererNVRHID3D12()
{
    ReleaseDeviceObjects();

    DestroyDeviceAndSwapchain();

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

void RendererNVRHID3D12::Initialize(void* hWnd)
{
    m_hWnd = (HWND)hWnd;

#if LOAD_WINPIX_GPU_CAPTURER_DLL
    // Check to see if a copy of WinPixGpuCapturer.dll has already been injected into the application.
    // This may happen if the application is launched through the PIX UI.
    if (GetModuleHandleW(L"WinPixGpuCapturer.dll") == 0)
    {
        const std::wstring dllPath = GetLatestWinPixGpuCapturerPath_Cpp17();
        if (!dllPath.empty())
            LoadLibraryW(dllPath.c_str());
    }
#endif

    CreateDevice();
    CreateSwapChain(hWnd);

    RendererNVRHI::Initialize(hWnd);
}

void RendererNVRHID3D12::SwapBuffers()
{
    assert(GetDeviceState() == DS_PRESENTING);
    if (GetDeviceState() != DS_PRESENTING)
        return;

    auto bufferIndex = m_SwapChain->GetCurrentBackBufferIndex();

    UINT presentFlags = 0;
    // Tearing is only allowed in windowed mode (i.e. it's an error in exclusive fullscreen mode)
    if (!GetVSyncStatus() && m_TearingSupported && !IsSwapChainFullscreen())
        presentFlags |= DXGI_PRESENT_ALLOW_TEARING;

    HRESULT hr = m_SwapChain->Present(GetVSyncStatus() ? 1 : 0, presentFlags);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        S3D_DBGPRINT("Warning: IDXGISwapChain::Present() failed with HRESULT 0x%08x (device removed)\n", hr); // Handled in BeginFrame()
    else
        S3D_VALIDATE_HRESULT(hr);

    m_FrameFence->SetEventOnCompletion(m_FrameCount, m_FrameFenceEvents[bufferIndex]);
    m_GraphicsQueue->Signal(m_FrameFence, m_FrameCount);
    m_FrameCount++;

    // Release resources which are no longer referenced by in-flight command lists
    m_pDevice->runGarbageCollection();

    Renderer::SwapBuffers();
}

void RendererNVRHID3D12::WaitForBackBuffer()
{
    // Wait for the GPU to finish the frame which last used this back buffer
    // (fences complete with UINT64_MAX when the device is removed, but don't rely on the events being signalled)
    const UINT bufferIndex = m_SwapChain->GetCurrentBackBufferIndex();
    while (WaitForSingleObject(m_FrameFenceEvents[bufferIndex], 100) == WAIT_TIMEOUT)
    {
        if (IsDeviceLost())
            break;
    }
}

const bool RendererNVRHID3D12::IsDeviceLost() const
{
    return m_bDeviceRecreationPending || (m_Device12 && FAILED(m_Device12->GetDeviceRemovedReason()));
}

const bool RendererNVRHID3D12::RecreateDevice()
{
    // Stays set until recreation succeeds, so that a failed attempt is retried (instead of rendering without a device)
    m_bDeviceRecreationPending = true;

    const HRESULT reason = m_Device12 ? m_Device12->GetDeviceRemovedReason() : E_FAIL;
    S3D_DBGPRINT("Warning: the D3D12 device was removed (reason: 0x%08x), recreating it\n", reason);
    (void)reason;

    // Release everything created with the removed device (CPU side copies of the resources are kept)
    ReleaseGPUResources();
    DestroyDeviceAndSwapchain();

    // The adapters may have changed (e.g. driver update), in which case the DXGI factory needs to be recreated
    if (!m_DxgiFactory2->IsCurrent())
    {
        m_DxgiFactory2 = nullptr;
        const HRESULT hres = CreateDXGIFactory2(
#if _DEBUG
            DXGI_CREATE_FACTORY_DEBUG,
#else
            0,
#endif
            IID_PPV_ARGS(&m_DxgiFactory2));
        if (FAILED(hres))
        {
            S3D_DBGPRINT("Error: CreateDXGIFactory2 failed\n");
            return false;
        }
    }

    CreateDevice();
    if (!m_Device12 || !m_pDevice)
    {
        S3D_DBGPRINT("Error: recreating the D3D12 device failed\n");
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
    S3D_DBGPRINT("Info: the D3D12 device was recreated\n");
    return true;
}

nvrhi::IFramebuffer* const RendererNVRHID3D12::GetBackBufferFramebuffer(const bool srgb) const
{
    if (!m_SwapChain || m_SwapChainFramebuffers.empty())
        return nullptr;

    const UINT bufferIndex = m_SwapChain->GetCurrentBackBufferIndex();
    return m_SwapChainFramebuffers[bufferIndex * 2 + (srgb ? 1 : 0)];
}

const Vec2i RendererNVRHID3D12::GetBackBufferSize() const
{
    return Vec2i(m_SwapChainDesc.Width, m_SwapChainDesc.Height);
}

nvrhi::RefCountPtr<IDXGIOutput> RendererNVRHID3D12::GetPrimaryOutput() const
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

const bool RendererNVRHID3D12::IsSwapChainFullscreen() const
{
    BOOL fullscreen = FALSE;
    if (m_SwapChain && SUCCEEDED(m_SwapChain->GetFullscreenState(&fullscreen, nullptr)))
        return fullscreen != FALSE;
    return false;
}

const bool RendererNVRHID3D12::IsFullscreenLost() const
{
    // DXGI automatically leaves exclusive fullscreen mode when the application loses focus (e.g. alt-tab)
    return IsFullscreen() && !IsSwapChainFullscreen();
}

const bool RendererNVRHID3D12::CanEnterFullscreen() const
{
    // DXGI only allows entering exclusive fullscreen mode while the window is in the foreground
    return m_hWnd && GetForegroundWindow() == m_hWnd && !IsIconic(m_hWnd);
}

const bool RendererNVRHID3D12::ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate)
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

void RendererNVRHID3D12::CreateDevice()
{
#if _DEBUG
    {
        nvrhi::RefCountPtr<ID3D12Debug> pDebug;
        HRESULT hr = D3D12GetDebugInterface(IID_PPV_ARGS(&pDebug));

        if (SUCCEEDED(hr))
            pDebug->EnableDebugLayer();
        else
        {
            S3D_VALIDATE_HRESULT(hr);
            S3D_DBGPRINT("Error: Cannot enable DX12 debug runtime, ID3D12Debug is not available.");
        }
    }

    {
        nvrhi::RefCountPtr<ID3D12Debug3> debugController3;
        HRESULT hr = D3D12GetDebugInterface(IID_PPV_ARGS(&debugController3));

        if (SUCCEEDED(hr))
            debugController3->SetEnableGPUBasedValidation(true);
        else
        {
            S3D_VALIDATE_HRESULT(hr);
            S3D_DBGPRINT("Error: Cannot enable GPU-based validation, ID3D12Debug3 is not available.");
        }
    }
#endif

    SelectAdapter();
    assert(m_DxgiAdapter);

#if _DEBUG
    VLDDisable();
#endif

    // Use the highest supported feature level. The shaders are compiled to Shader Model 5.0 DXBC,
    // so feature level 11_0 (the minimum supported by D3D12) is sufficient.
    const D3D_FEATURE_LEVEL featureLevels[] =
    {
        D3D_FEATURE_LEVEL_12_1,
        D3D_FEATURE_LEVEL_12_0,
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0
    };

    HRESULT hr = E_FAIL;
    for (const D3D_FEATURE_LEVEL featureLevel : featureLevels)
    {
        hr = D3D12CreateDevice(m_DxgiAdapter, featureLevel, IID_PPV_ARGS(&m_Device12));
        if (SUCCEEDED(hr))
        {
            S3D_DBGPRINT("Info: Created D3D12 device with feature level %u_%u\n", ((unsigned int)featureLevel >> 12) & 0xF, ((unsigned int)featureLevel >> 8) & 0xF);
            break;
        }
    }

#if _DEBUG
    VLDEnable();
#endif

    if (FAILED(hr))
    {
        S3D_VALIDATE_HRESULT(hr);
        S3D_DBGPRINT("Error: D3D12CreateDevice failed, error code = 0x%08x", hr);
        assert(false);
    }

#if _DEBUG
    nvrhi::RefCountPtr<ID3D12InfoQueue> pInfoQueue;
    m_Device12->QueryInterface(&pInfoQueue);

    if (pInfoQueue)
    {
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, true);
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, true);
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, true);

        D3D12_MESSAGE_ID disableMessageIDs[] = {
            D3D12_MESSAGE_ID_CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE,
            D3D12_MESSAGE_ID_CLEARRENDERTARGETVIEW_MISMATCHINGCLEARVALUE,
            D3D12_MESSAGE_ID_COMMAND_LIST_STATIC_DESCRIPTOR_RESOURCE_DIMENSION_MISMATCH, // descriptor validation doesn't understand acceleration structures
            D3D12_MESSAGE_ID_CREATERESOURCE_STATE_IGNORED, // NGX currently generates benign resource creation warnings
            D3D12_MESSAGE_ID_CREATEGRAPHICSPIPELINESTATE_RENDERTARGETVIEW_NOT_SET, // Depth-only passes use pixel shaders which output color (D3D9 legacy)
        };

        D3D12_INFO_QUEUE_FILTER filter = {};
        filter.DenyList.pIDList = disableMessageIDs;
        filter.DenyList.NumIDs = sizeof(disableMessageIDs) / sizeof(disableMessageIDs[0]);
        pInfoQueue->AddStorageFilterEntries(&filter);
    }
#endif

#if _DEBUG
    VLDDisable();
#endif

    D3D12_COMMAND_QUEUE_DESC queueDesc;
    ZeroMemory(&queueDesc, sizeof(queueDesc));
    queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queueDesc.NodeMask = 1;
    hr = m_Device12->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_GraphicsQueue));
    S3D_VALIDATE_HRESULT(hr);
    m_GraphicsQueue->SetName(L"Graphics Queue");

    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
    hr = m_Device12->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_ComputeQueue));
    S3D_VALIDATE_HRESULT(hr);
    m_ComputeQueue->SetName(L"Compute Queue");

    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_COPY;
    hr = m_Device12->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_CopyQueue));
    S3D_VALIDATE_HRESULT(hr);
    m_CopyQueue->SetName(L"Copy Queue");

#if _DEBUG
    VLDEnable();
#endif

    nvrhi::d3d12::DeviceDesc deviceDesc;
    deviceDesc.errorCB = &DefaultMessageCallback::GetInstance();
    deviceDesc.pDevice = m_Device12;
    deviceDesc.pGraphicsCommandQueue = m_GraphicsQueue;
    deviceDesc.pComputeCommandQueue = m_ComputeQueue;
    deviceDesc.pCopyCommandQueue = m_CopyQueue;
#if _DEBUG
    deviceDesc.logBufferLifetime = true;
#else
    deviceDesc.logBufferLifetime = false;
#endif
    // Directly indexed descriptor heaps (ResourceDescriptorHeap[] in HLSL) require Shader Model 6.6,
    // whereas the shaders are compiled to Shader Model 5.0, so they're not needed.
    deviceDesc.enableHeapDirectlyIndexed = false;

    m_pDevice = nvrhi::d3d12::createDevice(deviceDesc);

#if _DEBUG
    m_pDevice = nvrhi::validation::createValidationLayer(m_pDevice);
#endif

    // GPU timestamps for the profiler
    std::unique_ptr<GPUTimestampQueriesD3D12> timestampQueries(new GPUTimestampQueriesD3D12(m_Device12, m_GraphicsQueue));
    if (timestampQueries->IsValid())
        m_pTimestampQueries = std::move(timestampQueries);
    else
        S3D_DBGPRINT("Warning: GPU timestamp queries are not available, GPU profiling is disabled\n");
}

void RendererNVRHID3D12::SelectAdapter()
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

    // Pick the first hardware adapter which supports D3D12
    for (const nvrhi::RefCountPtr<IDXGIAdapter1>& adapter : candidates)
    {
        DXGI_ADAPTER_DESC1 desc;
        if (FAILED(adapter->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            continue;

        if (SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr)))
        {
            m_DxgiAdapter = nvrhi::RefCountPtr<IDXGIAdapter>(adapter.Get());

            char adapterName[128];
            WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapterName, sizeof(adapterName), nullptr, nullptr);
            S3D_DBGPRINT("Info: Using adapter \"%s\" (%llu MB dedicated video memory)\n", adapterName, (unsigned long long)(desc.DedicatedVideoMemory >> 20));
            (void)adapterName;
            return;
        }
    }

    S3D_DBGPRINT("Error: Cannot find any DXGI adapter supporting D3D12.\n");
}

const bool RendererNVRHID3D12::CreateSwapChain(void* hWnd)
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
    m_SwapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

    m_SwapChainDesc.Format = nvrhi::d3d12::convertFormat(SwapChainFormat);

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
    HRESULT hr = m_DxgiFactory2->CreateSwapChainForHwnd(m_GraphicsQueue, (HWND)hWnd, &m_SwapChainDesc, &m_FullScreenDesc, nullptr, &pSwapChain1);
    S3D_VALIDATE_HRESULT(hr);

    hr = pSwapChain1->QueryInterface(IID_PPV_ARGS(&m_SwapChain));
    S3D_VALIDATE_HRESULT(hr);

    if (!CreateRenderTargets())
        return false;

    hr = m_Device12->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_FrameFence));
    S3D_VALIDATE_HRESULT(hr);

    for (UINT bufferIndex = 0; bufferIndex < m_SwapChainDesc.BufferCount; bufferIndex++)
    {
        m_FrameFenceEvents.push_back(CreateEvent(nullptr, false, true, nullptr));
    }

    return true;
}

const bool Synesthesia3D::RendererNVRHID3D12::CreateRenderTargets()
{
    m_SwapChainBuffers.resize(m_SwapChainDesc.BufferCount);
    m_RhiSwapChainBuffers.resize(m_SwapChainDesc.BufferCount);
    m_SwapChainFramebuffers.resize(m_SwapChainDesc.BufferCount * 2);

    for (UINT n = 0; n < m_SwapChainDesc.BufferCount; n++)
    {
        const HRESULT hr = m_SwapChain->GetBuffer(n, IID_PPV_ARGS(&m_SwapChainBuffers[n]));
        S3D_VALIDATE_HRESULT(hr);
        if (FAILED(hr))
        {
            m_SwapChainFramebuffers.clear();
            m_RhiSwapChainBuffers.clear();
            m_SwapChainBuffers.clear();
            return false;
        }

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

        m_RhiSwapChainBuffers[n] = m_pDevice->createHandleForNativeTexture(nvrhi::ObjectTypes::D3D12_Resource, nvrhi::Object(m_SwapChainBuffers[n]), textureDesc);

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

void RendererNVRHID3D12::DestroyDeviceAndSwapchain()
{
    m_SwapChainFramebuffers.clear();
    m_RhiSwapChainBuffers.clear();

    ReleaseRenderTargets();

    m_pDevice = nullptr;

    for (auto fenceEvent : m_FrameFenceEvents)
    {
        // Fences of a removed device complete (with UINT64_MAX), but don't block forever in case the events aren't signalled
        WaitForSingleObject(fenceEvent, m_bDeviceRecreationPending ? 1000 : INFINITE);
        CloseHandle(fenceEvent);
    }

    m_FrameFenceEvents.clear();

    if (m_SwapChain)
    {
        m_SwapChain->SetFullscreenState(false, nullptr);
    }

    m_SwapChainBuffers.clear();

    // The GPU is idle at this point (see ReleaseRenderTargets())
    m_pTimestampQueries.reset();

    m_FrameFence = nullptr;
    m_SwapChain = nullptr;
    m_GraphicsQueue = nullptr;
    m_ComputeQueue = nullptr;
    m_CopyQueue = nullptr;
    m_Device12 = nullptr;
}

void RendererNVRHID3D12::ReleaseRenderTargets()
{
    if (m_pDevice)
    {
        // Make sure that all frames have finished rendering
        m_pDevice->waitForIdle();

        // Release all in-flight references to the render targets
        m_pDevice->runGarbageCollection();
    }

    // NVRHI's waitForIdle() only waits for the command lists it submitted, not for Present()
    // calls which came after them, so drain the graphics queue using the frame fence as well.
    if (m_GraphicsQueue && m_FrameFence)
    {
        const UINT64 fenceValue = m_FrameCount++;
        HRESULT hr = m_GraphicsQueue->Signal(m_FrameFence, fenceValue);
        S3D_VALIDATE_HRESULT(hr);

        if (SUCCEEDED(hr) && m_FrameFence->GetCompletedValue() < fenceValue)
        {
            const HANDLE fenceEvent = CreateEvent(nullptr, false, false, nullptr);
            hr = m_FrameFence->SetEventOnCompletion(fenceValue, fenceEvent);
            S3D_VALIDATE_HRESULT(hr);
            if (SUCCEEDED(hr))
                WaitForSingleObject(fenceEvent, INFINITE);
            CloseHandle(fenceEvent);
        }
    }

    // Set the events so that WaitForSingleObject in OneFrame will not hang later
    for (auto e : m_FrameFenceEvents)
        SetEvent(e);

    // Release the old buffers because ResizeBuffers requires that
    m_SwapChainFramebuffers.clear();
    m_RhiSwapChainBuffers.clear();
    m_SwapChainBuffers.clear();
}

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

void RendererNVRHID3D12::CheckDeviceCaps()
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
        const DXGI_FORMAT fmt = nvrhi::d3d12::convertFormat(SwapChainFormat);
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

    m_tDeviceCaps.nNumSimultaneousRTs = D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT;

    // Verify supported texture formats
    const D3D12_FORMAT_SUPPORT1 arrTextureTypeMap[] = {
        D3D12_FORMAT_SUPPORT1_TEXTURE2D,    // TT_1D (created as 2D textures, see TextureTypeNVRHI)
        D3D12_FORMAT_SUPPORT1_TEXTURE2D,    // TT_2D,
        D3D12_FORMAT_SUPPORT1_TEXTURE3D,    // TT_3D,
        D3D12_FORMAT_SUPPORT1_TEXTURECUBE,  // TT_CUBE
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
        D3D12_FEATURE_DATA_FORMAT_SUPPORT sampleSupport = { isDepthStencil ? DXGI_FORMAT_R24_UNORM_X8_TYPELESS : nvrhi::d3d12::convertFormat(format) };
        D3D12_FEATURE_DATA_FORMAT_SUPPORT targetSupport = { isDepthStencil ? DXGI_FORMAT_D24_UNORM_S8_UINT : nvrhi::d3d12::convertFormat(format) };
        assert(!isDepthStencil || format == nvrhi::Format::D24S8);

        if (FAILED(m_Device12->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &sampleSupport, sizeof(sampleSupport))))
            sampleSupport.Support1 = D3D12_FORMAT_SUPPORT1_NONE;

        if (FAILED(m_Device12->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &targetSupport, sizeof(targetSupport))))
            targetSupport.Support1 = D3D12_FORMAT_SUPPORT1_NONE;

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
                        (sampleSupport.Support1 & arrTextureTypeMap[tt]) &&
                        (sampleSupport.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE);
                    break;
                case BU_RENDERTAGET:
                    supported = !isDepthStencil &&
                        (targetSupport.Support1 & arrTextureTypeMap[tt]) &&
                        (targetSupport.Support1 & D3D12_FORMAT_SUPPORT1_RENDER_TARGET);
                    break;
                case BU_DEPTHSTENCIL:
                    supported = isDepthStencil && tt == TT_2D &&
                        (targetSupport.Support1 & D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL) &&
                        (sampleSupport.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE);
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

#endif // ENABLE_NVRHI_D3D12
