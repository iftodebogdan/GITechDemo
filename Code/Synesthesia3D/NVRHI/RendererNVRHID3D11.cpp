/**
 * @file        RendererNVRHID3D11.cpp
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

#include "RendererNVRHID3D11.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI_D3D11

#include <d3d11_4.h>

#include <nvrhi/validation.h>

#pragma comment(lib, "d3d11.lib")

/**
 * @brief   GPU timestamp queries implemented with D3D11 queries.
 *
 * @details Each frame slot has a TIMESTAMP_DISJOINT query, which brackets the frame's TIMESTAMP queries and provides
 *          their frequency (which may change between frames, in which case the timestamps are unreliable and discarded).
 *          NVRHI's D3D11 command lists execute their commands on the immediate context as they are recorded, so the
 *          queries are issued directly on the immediate context, in the right order relative to the frame's commands.
 */
class GPUTimestampQueriesD3D11 : public GPUTimestampQueriesNVRHI
{
public:
    GPUTimestampQueriesD3D11(ID3D11Device* const device, ID3D11DeviceContext* const context)
        : m_pContext(context)
        , m_bValid(true)
        , m_nCurrentFrameSlot(0)
    {
        D3D11_QUERY_DESC disjointDesc = { D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
        D3D11_QUERY_DESC timestampDesc = { D3D11_QUERY_TIMESTAMP, 0 };

        for (unsigned int slot = 0; slot < FRAME_SLOT_COUNT; slot++)
        {
            m_bValid = m_bValid && SUCCEEDED(device->CreateQuery(&disjointDesc, &m_pDisjointQuery[slot]));
            m_nSlotFrame[slot] = 0;
            m_tDisjointData[slot] = {};
            m_nTimestampCount[slot] = 0;
        }

        for (unsigned int i = 0; i < TIMESTAMP_COUNT; i++)
        {
            m_bValid = m_bValid && SUCCEEDED(device->CreateQuery(&timestampDesc, &m_pTimestampQuery[i]));
            m_nTimestamps[i] = 0;
        }
    }

    const bool IsValid() const { return m_bValid; }

    const unsigned int GetFrameSlotCount() const override { return FRAME_SLOT_COUNT; }
    const unsigned int GetTimestampsPerFrameSlot() const override { return TIMESTAMPS_PER_FRAME_SLOT; }

    void BeginFrame(nvrhi::ICommandList* const /*commandList*/, const unsigned int frameSlot) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        m_nCurrentFrameSlot = frameSlot;
        m_nSlotFrame[frameSlot] = 0;
        m_nTimestampCount[frameSlot] = 0;
        m_pContext->Begin(m_pDisjointQuery[frameSlot]);
    }

    void WriteTimestamp(nvrhi::ICommandList* const /*commandList*/, const unsigned int frameSlot, const unsigned int timestamp) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT && timestamp < TIMESTAMPS_PER_FRAME_SLOT);
        m_pContext->End(m_pTimestampQuery[frameSlot * TIMESTAMPS_PER_FRAME_SLOT + timestamp]);
    }

    void Resolve(nvrhi::ICommandList* const /*commandList*/, const unsigned int frameSlot, const unsigned int timestampCount) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT && timestampCount <= TIMESTAMPS_PER_FRAME_SLOT);
        m_nTimestampCount[frameSlot] = timestampCount;
        m_pContext->End(m_pDisjointQuery[frameSlot]);
    }

    void SignalFrameSubmitted(const unsigned long long frameIndex) override
    {
        m_nSlotFrame[m_nCurrentFrameSlot] = frameIndex;
    }

    const bool IsFrameComplete(const unsigned long long frameIndex) const override
    {
        for (unsigned int slot = 0; slot < FRAME_SLOT_COUNT; slot++)
        {
            if (m_nSlotFrame[slot] == frameIndex)
            {
                // NB: don't flush, the frame has been submitted already (presentation flushes the immediate context)
                return m_pContext->GetData(m_pDisjointQuery[slot], &m_tDisjointData[slot], sizeof(m_tDisjointData[slot]), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
            }
        }

        return false;
    }

    const unsigned long long* const GetTimestamps(const unsigned int frameSlot) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        if (m_tDisjointData[frameSlot].Disjoint)
            return nullptr;

        // The timestamps were recorded before the end of the disjoint query, which has completed
        unsigned long long* const timestamps = m_nTimestamps + frameSlot * TIMESTAMPS_PER_FRAME_SLOT;
        for (unsigned int i = 0; i < m_nTimestampCount[frameSlot]; i++)
        {
            if (m_pContext->GetData(m_pTimestampQuery[frameSlot * TIMESTAMPS_PER_FRAME_SLOT + i], &timestamps[i], sizeof(UINT64), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
                return nullptr;
        }

        return timestamps;
    }

    const unsigned long long GetFrequency(const unsigned int frameSlot) const override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        return m_tDisjointData[frameSlot].Frequency;
    }

private:
    // More frame slots than frames in flight, so that results are always available before a slot is reused
    enum { FRAME_SLOT_COUNT = 4 };
    enum { TIMESTAMPS_PER_FRAME_SLOT = 512 };
    enum { TIMESTAMP_COUNT = FRAME_SLOT_COUNT * TIMESTAMPS_PER_FRAME_SLOT };

    nvrhi::RefCountPtr<ID3D11DeviceContext> m_pContext;
    nvrhi::RefCountPtr<ID3D11Query>         m_pDisjointQuery[FRAME_SLOT_COUNT];
    nvrhi::RefCountPtr<ID3D11Query>         m_pTimestampQuery[TIMESTAMP_COUNT];
    bool                                    m_bValid;

    unsigned int                                    m_nCurrentFrameSlot;
    unsigned long long                              m_nSlotFrame[FRAME_SLOT_COUNT];         // Frame index recorded in each slot
    unsigned int                                    m_nTimestampCount[FRAME_SLOT_COUNT];
    mutable D3D11_QUERY_DATA_TIMESTAMP_DISJOINT     m_tDisjointData[FRAME_SLOT_COUNT];
    unsigned long long                              m_nTimestamps[TIMESTAMP_COUNT];
};

RendererNVRHID3D11::RendererNVRHID3D11()
{
    m_eAPI = API_NVRHI_D3D11;
}

RendererNVRHID3D11::~RendererNVRHID3D11()
{
    ReleaseDeviceObjects();

    DestroyDeviceAndSwapchain();
}

void RendererNVRHID3D11::Initialize(void* hWnd)
{
    m_hWnd = (HWND)hWnd;

    CreateDevice();
    CreateSwapChain(hWnd);

    RendererNVRHI::Initialize(hWnd);
}

const bool RendererNVRHID3D11::IsAdapterSupported(IDXGIAdapter1* const adapter) const
{
    // The shaders are compiled to Shader Model 5.0, which requires feature level 11_0
    const D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    return SUCCEEDED(D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, &featureLevel, 1, D3D11_SDK_VERSION, nullptr, nullptr, nullptr));
}

const bool RendererNVRHID3D11::CreateDevice()
{
    SelectAdapter();
    assert(m_DxgiAdapter);
    if (!m_DxgiAdapter)
        return false;

    // NB: not D3D11_CREATE_DEVICE_SINGLETHREADED, since resources are created by the loading threads
    UINT flags = 0;
#if _DEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    // Use the highest supported feature level. The shaders are compiled to Shader Model 5.0 DXBC,
    // so feature level 11_0 is sufficient.
    const D3D_FEATURE_LEVEL featureLevels[] =
    {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0
    };

#if _DEBUG
    VLDDisable();
#endif

    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(m_DxgiAdapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags,
        featureLevels, sizeof(featureLevels) / sizeof(featureLevels[0]), D3D11_SDK_VERSION,
        &m_Device11, &featureLevel, &m_ImmediateContext);

#if _DEBUG
    if (hr == DXGI_ERROR_SDK_COMPONENT_MISSING)
    {
        // The debug layer requires the "Graphics Tools" optional Windows feature
        S3D_DBGPRINT("Warning: the D3D11 debug layer is not installed, creating the device without it\n");
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDevice(m_DxgiAdapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags,
            featureLevels, sizeof(featureLevels) / sizeof(featureLevels[0]), D3D11_SDK_VERSION,
            &m_Device11, &featureLevel, &m_ImmediateContext);
    }

    VLDEnable();
#endif

    if (FAILED(hr))
    {
        S3D_VALIDATE_HRESULT(hr);
        S3D_DBGPRINT("Error: D3D11CreateDevice failed, error code = 0x%08x", hr);
        assert(false);
        return false;
    }

    S3D_DBGPRINT("Info: Created D3D11 device with feature level %u_%u\n", ((unsigned int)featureLevel >> 12) & 0xF, ((unsigned int)featureLevel >> 8) & 0xF);

    // The immediate context is used by the render thread outside of frames (presentation, query results, GPU drains)
    // while other threads upload resources (see RendererNVRHI::SupportsConcurrentCommandLists()), so serialize its use
    nvrhi::RefCountPtr<ID3D11Multithread> pMultithread;
    if (SUCCEEDED(m_ImmediateContext->QueryInterface(IID_PPV_ARGS(&pMultithread))))
        pMultithread->SetMultithreadProtected(TRUE);
    else
        S3D_DBGPRINT("Warning: ID3D11Multithread is not available, the immediate context isn't multithread protected\n");

    // Frame pacing: Present() blocks while this many frames are queued, which matches the frames in flight of the D3D12
    // backend (it waits for the GPU to finish the frame which last used the back buffer about to be rendered to).
    // NB: frame latency waitable objects (DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) would be more precise,
    // but DXGI doesn't allow exclusive fullscreen mode for swap chains which use them.
    nvrhi::RefCountPtr<IDXGIDevice1> pDxgiDevice;
    if (SUCCEEDED(m_Device11->QueryInterface(IID_PPV_ARGS(&pDxgiDevice))))
    {
        hr = pDxgiDevice->SetMaximumFrameLatency(MaxFrameLatency);
        S3D_VALIDATE_HRESULT(hr);
    }

#if _DEBUG
    nvrhi::RefCountPtr<ID3D11InfoQueue> pInfoQueue;
    m_Device11->QueryInterface(IID_PPV_ARGS(&pInfoQueue));

    if (pInfoQueue)
    {
        pInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_WARNING, true);
        pInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_CORRUPTION, true);
        pInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_ERROR, true);

        D3D11_MESSAGE_ID disableMessageIDs[] = {
            D3D11_MESSAGE_ID_DEVICE_DRAW_RENDERTARGETVIEW_NOT_SET, // Depth-only passes use pixel shaders which output color (D3D9 legacy)
        };

        D3D11_INFO_QUEUE_FILTER filter = {};
        filter.DenyList.pIDList = disableMessageIDs;
        filter.DenyList.NumIDs = sizeof(disableMessageIDs) / sizeof(disableMessageIDs[0]);
        pInfoQueue->AddStorageFilterEntries(&filter);
    }
#endif

    nvrhi::d3d11::DeviceDesc deviceDesc;
    deviceDesc.messageCallback = GetMessageCallback();
    deviceDesc.context = m_ImmediateContext;

    m_pDevice = nvrhi::d3d11::createDevice(deviceDesc);

#if _DEBUG
    m_pDevice = nvrhi::validation::createValidationLayer(m_pDevice);
#endif

    // GPU timestamps for the profiler
    std::unique_ptr<GPUTimestampQueriesD3D11> timestampQueries(new GPUTimestampQueriesD3D11(m_Device11, m_ImmediateContext));
    if (timestampQueries->IsValid())
        m_pTimestampQueries = std::move(timestampQueries);
    else
        S3D_DBGPRINT("Warning: GPU timestamp queries are not available, GPU profiling is disabled\n");

    return m_pDevice != nullptr;
}

void RendererNVRHID3D11::DestroyDevice()
{
    m_pTimestampQueries.reset();

    if (m_ImmediateContext)
    {
        m_ImmediateContext->ClearState();
        m_ImmediateContext->Flush();
    }

    m_ImmediateContext = nullptr;
    m_Device11 = nullptr;
}

IUnknown* const RendererNVRHID3D11::GetSwapChainDevice() const
{
    return m_Device11;
}

const UINT RendererNVRHID3D11::GetBackBufferHandleCount() const
{
    // D3D11 flip model swap chains only expose buffer 0, which always is the current back buffer
    return 1;
}

const UINT RendererNVRHID3D11::GetCurrentBackBufferHandleIndex() const
{
    return 0;
}

nvrhi::TextureHandle RendererNVRHID3D11::CreateBackBufferHandle(const UINT index, const nvrhi::TextureDesc& desc)
{
    assert(index == 0);

    const HRESULT hr = m_SwapChain->GetBuffer(index, IID_PPV_ARGS(&m_SwapChainBuffer));
    S3D_VALIDATE_HRESULT(hr);
    if (FAILED(hr))
        return nullptr;

    return m_pDevice->createHandleForNativeTexture(nvrhi::ObjectTypes::D3D11_Resource, nvrhi::Object(m_SwapChainBuffer.Get()), desc);
}

void RendererNVRHID3D11::ReleaseNativeBackBuffers()
{
    m_SwapChainBuffer = nullptr;
}

void RendererNVRHID3D11::DrainGPU()
{
    // Unbind everything (ResizeBuffers() requires all references to the back buffers to be released, including
    // the immediate context's bindings), and submit any pending commands. NVRHI's waitForIdle() has already waited
    // for the GPU (see ReleaseRenderTargets()).
    if (m_ImmediateContext)
    {
        m_ImmediateContext->ClearState();
        m_ImmediateContext->Flush();
    }
}

const HRESULT RendererNVRHID3D11::GetDeviceRemovedReason() const
{
    return m_Device11 ? m_Device11->GetDeviceRemovedReason() : S_OK;
}

const unsigned int RendererNVRHID3D11::QueryFormatSupport(const DXGI_FORMAT format) const
{
    UINT support = 0;
    if (FAILED(m_Device11->CheckFormatSupport(format, &support)))
        return 0;

    unsigned int flags = 0;
    if (support & D3D11_FORMAT_SUPPORT_TEXTURE1D)       flags |= FS_TEXTURE1D;
    if (support & D3D11_FORMAT_SUPPORT_TEXTURE2D)       flags |= FS_TEXTURE2D;
    if (support & D3D11_FORMAT_SUPPORT_TEXTURE3D)       flags |= FS_TEXTURE3D;
    if (support & D3D11_FORMAT_SUPPORT_TEXTURECUBE)     flags |= FS_TEXTURECUBE;
    if (support & D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)   flags |= FS_SHADER_SAMPLE;
    if (support & D3D11_FORMAT_SUPPORT_RENDER_TARGET)   flags |= FS_RENDER_TARGET;
    if (support & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL)   flags |= FS_DEPTH_STENCIL;
    return flags;
}

const DXGI_FORMAT RendererNVRHID3D11::ConvertFormat(const nvrhi::Format format) const
{
    return nvrhi::d3d11::convertFormat(format);
}

#endif // ENABLE_NVRHI_D3D11
