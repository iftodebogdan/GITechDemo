#include "stdafx.h"

#include "RendererNVRHID3D12.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI_D3D12

//#define LOAD_WINPIX_GPU_CAPTURER_DLL (_PROFILE || _DEBUG)

// GPU-based validation, on top of the debug layer that Debug builds enable: a part of the D3D12 debug layer that checks
// resource states and descriptors as the GPU executes the commands. It makes Debug builds much slower: the first frame
// (and the first one after a device recreation) takes ~40 s, since every pipeline gets created in it, and later frames
// ~100 ms at 1440p. Set it to (0) for faster Debug iterations.
#define NVRHI_D3D12_GPU_BASED_VALIDATION (_DEBUG)

#if LOAD_WINPIX_GPU_CAPTURER_DLL
#include <filesystem>
#include <shlobj.h>
#endif

#include <nvrhi/validation.h>

#pragma comment(lib, "d3d12.lib")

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

    const unsigned long long* const GetTimestamps(const unsigned int frameSlot) override
    {
        assert(frameSlot < FRAME_SLOT_COUNT);
        return m_pMappedTimestamps + frameSlot * TIMESTAMPS_PER_FRAME_SLOT;
    }

    const unsigned long long GetFrequency(const unsigned int /*frameSlot*/) const override
    {
        // The timestamp frequency of a D3D12 command queue doesn't change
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
}

RendererNVRHID3D12::~RendererNVRHID3D12()
{
    ReleaseDeviceObjects();

    DestroyDeviceAndSwapchain();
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

    CreateInitialDevice();
    CreateSwapChain(hWnd);

    RendererNVRHI::Initialize(hWnd);
}

const bool RendererNVRHID3D12::WaitForBackBuffer()
{
    // Wait for the GPU to finish the frame which last used this back buffer
    // (fences complete with UINT64_MAX when the device is removed, but don't rely on the events being signalled)
    const UINT bufferIndex = m_SwapChain->GetCurrentBackBufferIndex();
    while (WaitForSingleObject(m_FrameFenceEvents[bufferIndex], 100) == WAIT_TIMEOUT)
    {
        if (IsDeviceLost())
            break;
    }

    return true;
}

const bool RendererNVRHID3D12::IsAdapterSupported(IDXGIAdapter1* const adapter) const
{
    return SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr));
}

const bool RendererNVRHID3D12::CreateDevice()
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

#if NVRHI_D3D12_GPU_BASED_VALIDATION
    {
        nvrhi::RefCountPtr<ID3D12Debug3> debugController3;
        HRESULT hr = D3D12GetDebugInterface(IID_PPV_ARGS(&debugController3));

        if (SUCCEEDED(hr))
        {
            debugController3->SetEnableGPUBasedValidation(true);
            S3D_DBGPRINT("Info: GPU-based validation enabled (see NVRHI_D3D12_GPU_BASED_VALIDATION)\n");
        }
        else
        {
            S3D_VALIDATE_HRESULT(hr);
            S3D_DBGPRINT("Error: Cannot enable GPU-based validation, ID3D12Debug3 is not available.");
        }
    }
#endif
#endif

    SelectAdapter();
    assert(m_DxgiAdapter);
    if (!m_DxgiAdapter)
        return false;

#if _DEBUG
    VLDDisable();
#endif

    // Use the highest supported feature level. Feature level 11_0 (the minimum supported by D3D12) is sufficient:
    // the shaders are compiled to Shader Model 6.0 DXIL, which is checked for separately below.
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
        return false;
    }

    // Shaders are compiled to Shader Model 6.0 (see ShaderCompilerNVRHI)
    D3D12_FEATURE_DATA_SHADER_MODEL shaderModel = { D3D_SHADER_MODEL_6_0 };
    if (FAILED(m_Device12->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaderModel, sizeof(shaderModel))) ||
        shaderModel.HighestShaderModel < D3D_SHADER_MODEL_6_0)
    {
        S3D_DBGPRINT("Error: the D3D12 device doesn't support Shader Model 6.0\n");
        assert(false);
        m_Device12 = nullptr;
        return false;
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
    // Queue creation fails if the device was removed right after its creation (e.g. a GPU reset in progress, see
    // RendererNVRHIDXGI::CreateInitialDevice() and RecreateDevice(), which retry)
    struct { D3D12_COMMAND_LIST_TYPE type; nvrhi::RefCountPtr<ID3D12CommandQueue>* queue; const wchar_t* name; } const queues[] =
    {
        // (std::addressof, since RefCountPtr overloads operator&)
        { D3D12_COMMAND_LIST_TYPE_DIRECT, std::addressof(m_GraphicsQueue), L"Graphics Queue" },
        { D3D12_COMMAND_LIST_TYPE_COMPUTE, std::addressof(m_ComputeQueue), L"Compute Queue" },
        { D3D12_COMMAND_LIST_TYPE_COPY, std::addressof(m_CopyQueue), L"Copy Queue" },
    };
    bool queuesCreated = true;
    for (const auto& q : queues)
    {
        queueDesc.Type = q.type;
        hr = m_Device12->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&(*q.queue)));
        if (FAILED(hr))
        {
            S3D_DBGPRINT("Error: CreateCommandQueue failed, error code = 0x%08x\n", hr);
            queuesCreated = false;
            break;
        }
        (*q.queue)->SetName(q.name);
    }

#if _DEBUG
    VLDEnable();
#endif

    if (!queuesCreated)
        return false;

    nvrhi::d3d12::DeviceDesc deviceDesc;
    deviceDesc.errorCB = GetMessageCallback();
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

    return m_pDevice != nullptr;
}

void RendererNVRHID3D12::DestroyDevice()
{
    // The GPU is idle at this point (see RendererNVRHIDXGI::ReleaseRenderTargets())
    m_pTimestampQueries.reset();

    m_GraphicsQueue = nullptr;
    m_ComputeQueue = nullptr;
    m_CopyQueue = nullptr;
    m_Device12 = nullptr;
}

IUnknown* const RendererNVRHID3D12::GetSwapChainDevice() const
{
    // D3D12 swap chains present through a command queue
    return m_GraphicsQueue;
}

void RendererNVRHID3D12::OnSwapChainCreated()
{
    HRESULT hr = m_Device12->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_FrameFence));
    S3D_VALIDATE_HRESULT(hr);
    (void)hr;

    for (UINT bufferIndex = 0; bufferIndex < m_SwapChainDesc.BufferCount; bufferIndex++)
    {
        m_FrameFenceEvents.push_back(CreateEvent(nullptr, false, true, nullptr));
    }
}

void RendererNVRHID3D12::OnSwapChainDestroying()
{
    for (auto fenceEvent : m_FrameFenceEvents)
    {
        // Fences of a removed device complete (with UINT64_MAX), but don't block forever in case the events aren't signalled
        WaitForSingleObject(fenceEvent, m_bDeviceRecreationPending ? 1000 : INFINITE);
        CloseHandle(fenceEvent);
    }

    m_FrameFenceEvents.clear();
    m_FrameFence = nullptr;
}

const UINT RendererNVRHID3D12::GetBackBufferHandleCount() const
{
    return m_SwapChainDesc.BufferCount;
}

const UINT RendererNVRHID3D12::GetCurrentBackBufferHandleIndex() const
{
    return m_SwapChain->GetCurrentBackBufferIndex();
}

nvrhi::TextureHandle RendererNVRHID3D12::CreateBackBufferHandle(const UINT index, const nvrhi::TextureDesc& desc)
{
    if (m_SwapChainBuffers.size() <= index)
        m_SwapChainBuffers.resize(index + 1);

    const HRESULT hr = m_SwapChain->GetBuffer(index, IID_PPV_ARGS(&m_SwapChainBuffers[index]));
    S3D_VALIDATE_HRESULT(hr);
    if (FAILED(hr))
        return nullptr;

    return m_pDevice->createHandleForNativeTexture(nvrhi::ObjectTypes::D3D12_Resource, nvrhi::Object(m_SwapChainBuffers[index]), desc);
}

void RendererNVRHID3D12::ReleaseNativeBackBuffers()
{
    m_SwapChainBuffers.clear();
}

void RendererNVRHID3D12::DrainGPU()
{
    // NVRHI's waitForIdle() only waits for the command lists it submitted, not for Present()
    // calls which came after them, so drain the graphics queue using the frame fence as well.
    // A removed device has no work left (and signalling its queue fails).
    if (m_GraphicsQueue && m_FrameFence && !IsDeviceLost())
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

    // Set the events so that WaitForBackBuffer() will not hang later
    for (auto e : m_FrameFenceEvents)
        SetEvent(e);
}

void RendererNVRHID3D12::OnPresented(const UINT backBufferHandleIndex)
{
    // The back buffer's event is set once the GPU has finished this frame (see WaitForBackBuffer())
    m_FrameFence->SetEventOnCompletion(m_FrameCount, m_FrameFenceEvents[backBufferHandleIndex]);
    m_GraphicsQueue->Signal(m_FrameFence, m_FrameCount);
    m_FrameCount++;
}

const HRESULT RendererNVRHID3D12::GetDeviceRemovedReason() const
{
    return m_Device12 ? m_Device12->GetDeviceRemovedReason() : S_OK;
}

const unsigned int RendererNVRHID3D12::QueryFormatSupportDXGI(const DXGI_FORMAT format) const
{
    D3D12_FEATURE_DATA_FORMAT_SUPPORT support = { format };
    if (FAILED(m_Device12->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof(support))))
        return 0;

    unsigned int flags = 0;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_TEXTURE1D)     flags |= FS_TEXTURE1D;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_TEXTURE2D)     flags |= FS_TEXTURE2D;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_TEXTURE3D)     flags |= FS_TEXTURE3D;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_TEXTURECUBE)   flags |= FS_TEXTURECUBE;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE) flags |= FS_SHADER_SAMPLE;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_RENDER_TARGET) flags |= FS_RENDER_TARGET;
    if (support.Support1 & D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL) flags |= FS_DEPTH_STENCIL;
    return flags;
}

const DXGI_FORMAT RendererNVRHID3D12::ConvertFormat(const nvrhi::Format format) const
{
    return nvrhi::d3d12::convertFormat(format);
}

#endif // ENABLE_NVRHI_D3D12
