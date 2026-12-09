#include "stdafx.h"

#include "RendererNVRHI.h"
using namespace Synesthesia3D;

#if ENABLE_NVRHI

//#define LOAD_RENDERDOC_DLL (_PROFILE || _DEBUG)

#if LOAD_RENDERDOC_DLL
#include "renderdoc_app.h"
#endif

#include "ShaderCompilerNVRHI.h"

#include "ResourceManagerNVRHI.h"
#include "RenderStateNVRHI.h"
#include "SamplerStateNVRHI.h"
#include "ProfilerNVRHI.h"
#include "ShaderProgramNVRHI.h"
#include "TextureNVRHI.h"
#include "RenderTargetNVRHI.h"
#include "VertexBufferNVRHI.h"
#include "VertexFormatNVRHI.h"
#include "IndexBufferNVRHI.h"

#include "MappingsNVRHI.h"

#if _DEBUG
#pragma comment(lib, "NVRHI_x64_Debug.lib")
#elif _PROFILE
#pragma comment(lib, "NVRHI_x64_Profile.lib")
#elif NDEBUG
#pragma comment(lib, "NVRHI_x64_Release.lib")
#endif

namespace
{
    // Builds cache keys out of 64 bit values
    struct KeyBuilder
    {
        std::vector<unsigned long long> key;

        KeyBuilder() { key.reserve(64); }

        void Add(const unsigned long long value) { key.push_back(value); }
        void AddPtr(const void* const ptr) { key.push_back((unsigned long long)(uintptr_t)ptr); }

        const unsigned long long GetHash() const
        {
            // FNV-1a
            unsigned long long hash = 14695981039346656037ull;
            const unsigned char* const bytes = (const unsigned char*)key.data();
            for (size_t i = 0, n = key.size() * sizeof(unsigned long long); i < n; i++)
            {
                hash ^= bytes[i];
                hash *= 1099511628211ull;
            }
            return hash;
        }
    };

    const unsigned long long FloatBits(const float f)
    {
        unsigned int bits;
        memcpy(&bits, &f, sizeof(bits));
        return bits;
    }

    // Number of frames after which unused binding sets are released
    const unsigned long long BINDING_SET_CACHE_LIFETIME = 120;

    // Used to generate the mip chains of render targets (D3D9's D3DUSAGE_AUTOGENMIPMAP equivalent)
    // NB: in SPIR-V, the resources are in descriptor set 1 (pixel shader, see ShaderCompilerNVRHI), with explicit
    // binding numbers (t0 and s0 would both be binding 0), see GetMipGenSamplerSlot().
    const char* const MIP_GEN_SHADER_SOURCE =
        "#ifdef __spirv__                                                               \n"
        "[[vk::binding(0, 1)]]                                                          \n"
        "#endif                                                                         \n"
        "Texture2D<float4> SrcMip : register(t0);                                       \n"
        "#ifdef __spirv__                                                               \n"
        "[[vk::binding(1, 1)]]                                                          \n"
        "#endif                                                                         \n"
        "SamplerState LinearClampSampler : register(s0);                                \n"
        "                                                                               \n"
        "void vsmain(uint vertexId : SV_VertexID,                                       \n"
        "    out float4 position : SV_Position, out float2 texCoord : TEXCOORD0)        \n"
        "{                                                                              \n"
        "    texCoord = float2((vertexId << 1) & 2, vertexId & 2);                      \n"
        "    position = float4(texCoord * float2(2.f, -2.f) + float2(-1.f, 1.f), 0.f, 1.f); \n"
        "}                                                                              \n"
        "                                                                               \n"
        "float4 psmain(float4 position : SV_Position, float2 texCoord : TEXCOORD0) : SV_Target \n"
        "{                                                                              \n"
        "    return SrcMip.SampleLevel(LinearClampSampler, texCoord, 0.f);              \n"
        "}                                                                              \n";

    struct DefaultMessageCallback : public nvrhi::IMessageCallback
    {
        void message(nvrhi::MessageSeverity severity, const char* messageText) override
        {
            const char* severityString = "";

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

            S3D_DBGPRINT("%s: %s\n", severityString, messageText);
            (void)severityString;

            // Errors are expected once the device is lost (e.g. NVRHI's Vulkan backend reports failed submissions as
            // "Device Removed!"). The device is then recreated (see RendererNVRHI::BeginFrame()).
            RendererNVRHI* const renderer = RendererNVRHI::GetInstance();
            assert(severity == nvrhi::MessageSeverity::Info || severity == nvrhi::MessageSeverity::Warning ||
                (renderer && renderer->IsDeviceLost()));
            (void)renderer;
        }
    };
}

nvrhi::IMessageCallback* const RendererNVRHI::GetMessageCallback()
{
    static DefaultMessageCallback instance;
    return &instance;
}

RendererNVRHI::RendererNVRHI()
    : m_nFrameIndex(0)
    , m_bVSync(false)
    , m_bFullscreen(false)
    , m_nRefreshRate(0)
    , m_vFullscreenSize(0, 0)
{
    for (unsigned int i = 0; i < SPT_MAX; i++)
        m_pActiveProgram[i] = nullptr;

    for (unsigned int i = 0; i < MAX_NUM_PSAMPLERS; i++)
        m_pBoundTexture[i] = nullptr;

    InitializeRenderDoc();
}

RendererNVRHI::~RendererNVRHI()
{
    // Derived classes must call ReleaseDeviceObjects() before destroying the device
    assert(!m_pImmediateGraphicsCommandList);
}

RendererNVRHI* const RendererNVRHI::GetInstance()
{
    assert(!ms_pInstance || ms_pInstance->GetAPI() == API_NVRHI_D3D11 || ms_pInstance->GetAPI() == API_NVRHI_D3D12 || ms_pInstance->GetAPI() == API_NVRHI_VULKAN);
    return static_cast<RendererNVRHI*>(Renderer::GetInstance());
}

void RendererNVRHI::Initialize(void* hWnd)
{
    CheckDeviceCaps();

    m_tRenderThreadId = std::this_thread::get_id();

    CreateDeviceObjects();

    m_pResourceManager = new ResourceManagerNVRHI();
    m_pRenderStateManager = new RenderStateNVRHI();
    m_pSamplerStateManager = new SamplerStateNVRHI();

    m_pProfiler = new ProfilerNVRHI();

    OnRenderTargetChanged();

    SetDeviceState(DS_READY);
}

void RendererNVRHI::CreateDeviceObjects()
{
    m_pImmediateGraphicsCommandList = m_pDevice->createCommandList();

    // Only one immediate command list can be open at a time (NVRHI's programming guide), so where uploads can be recorded
    // while a frame is (see SupportsConcurrentCommandLists()), the upload command list isn't one. On D3D11, all command
    // lists have to be immediate (they're all the immediate context), and uploads wait for the end of the frame.
    m_pUploadCommandList = m_pDevice->createCommandList(
        nvrhi::CommandListParameters().setEnableImmediateExecution(!SupportsConcurrentCommandLists()));

    CreateInternalResources();
}

void RendererNVRHI::ReleaseGPUResources()
{
    // All the resources' GPU objects (their CPU side copies are kept, see Buffer)
    if (m_pResourceManager)
    {
        m_pResourceManager->UnbindAll();

        // NB: ResourceManager::UnbindAll() doesn't unbind shader programs (D3D9 shaders survive a device reset)
        for (unsigned int i = 0, n = m_pResourceManager->GetShaderProgramCount(); i < n; i++)
        {
            ShaderProgramNVRHI* const program = static_cast<ShaderProgramNVRHI*>(m_pResourceManager->GetShaderProgram(i));
            if (program)
                program->ReleaseDeviceObjects();
        }
    }

    // The renderer's own objects (caches, internal resources, command lists)
    ReleaseDeviceObjects();
}

void RendererNVRHI::RecreateGPUResources()
{
    CreateDeviceObjects();

    if (m_pResourceManager)
    {
        for (unsigned int i = 0, n = m_pResourceManager->GetShaderProgramCount(); i < n; i++)
        {
            ShaderProgramNVRHI* const program = static_cast<ShaderProgramNVRHI*>(m_pResourceManager->GetShaderProgram(i));
            if (program)
                program->CreateDeviceObjects();
        }

        // Recreates and uploads the GPU objects of vertex formats, buffers, textures and render targets
        m_pResourceManager->BindAll();
    }

    if (!RenderTarget::GetActiveRenderTarget())
        OnRenderTargetChanged();
}

void RendererNVRHI::CreateInternalResources()
{
    // Dummy textures, bound to the texture slots for which no texture has been set
    for (unsigned int tt = 0; tt < TT_MAX; tt++)
    {
        nvrhi::TextureDesc desc;
        desc.setWidth(1)
            .setHeight(1)
            .setDepth(1)
            .setArraySize(tt == TT_CUBE ? 6 : 1)
            .setMipLevels(1)
            .setFormat(nvrhi::Format::RGBA8_UNORM)
            .setDimension(TextureTypeNVRHI[tt])
            .setDebugName("DummyTexture")
            .setInitialState(nvrhi::ResourceStates::ShaderResource)
            .setKeepInitialState(true);
        m_pDummyTexture[tt] = m_pDevice->createTexture(desc);
        assert(m_pDummyTexture[tt]);
    }

    // Zero filled vertex buffer, for vertex shader inputs not provided by the vertex format
    nvrhi::BufferDesc vbDesc;
    vbDesc.setByteSize(VertexFormatNVRHI::DummyVertexBufferSize)
        .setIsVertexBuffer(true)
        .setDebugName("ZeroVertexBuffer")
        .setInitialState(nvrhi::ResourceStates::VertexBuffer)
        .setKeepInitialState(true);
    m_pZeroVertexBuffer = m_pDevice->createBuffer(vbDesc);
    assert(m_pZeroVertexBuffer);

    ExecuteCommands(
        [this](nvrhi::ICommandList* commandList)
        {
            const unsigned char zeros[VertexFormatNVRHI::DummyVertexBufferSize] = {};
            commandList->writeBuffer(m_pZeroVertexBuffer, zeros, sizeof(zeros));

            for (unsigned int tt = 0; tt < TT_MAX; tt++)
                for (unsigned int slice = 0; slice < (tt == TT_CUBE ? 6u : 1u); slice++)
                    commandList->writeTexture(m_pDummyTexture[tt], slice, 0, zeros, 4, 4);
        }
    );

    // Mip generation
    m_pMipGenVS = CompileInternalShader(MIP_GEN_SHADER_SOURCE, "vsmain", nvrhi::ShaderType::Vertex, "MipGenVS");
    m_pMipGenPS = CompileInternalShader(MIP_GEN_SHADER_SOURCE, "psmain", nvrhi::ShaderType::Pixel, "MipGenPS");

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.visibility = nvrhi::ShaderType::Pixel;
    if (GetShaderBytecodeFormat() == ShaderBytecodeFormat::SPIRV)
    {
        // See MIP_GEN_SHADER_SOURCE and ShaderProgramNVRHI::CreateDeviceObjects()
        layoutDesc.setRegisterSpaceAndDescriptorSet(1);
        layoutDesc.bindingOffsets = nvrhi::VulkanBindingOffsets().setShaderResourceOffset(0).setSamplerOffset(0)
            .setConstantBufferOffset(0).setUnorderedAccessViewOffset(0);
    }
    layoutDesc.bindings.push_back(nvrhi::BindingLayoutItem::Texture_SRV(0));
    layoutDesc.bindings.push_back(nvrhi::BindingLayoutItem::Sampler(GetMipGenSamplerSlot()));
    m_pMipGenBindingLayout = m_pDevice->createBindingLayout(layoutDesc);
    assert(m_pMipGenBindingLayout);

    nvrhi::SamplerDesc samplerDesc;
    samplerDesc.setAllFilters(true).setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    m_pMipGenSampler = m_pDevice->createSampler(samplerDesc);
    assert(m_pMipGenSampler);
}

void RendererNVRHI::WriteConstantBuffer(nvrhi::ICommandList* const commandList, ShaderProgramNVRHI::ConstantBuffer& cb)
{
    // Volatile buffers with a fixed number of versions (Vulkan): each write takes a version, which can only be reused
    // once the GPU has finished the frame which used it. So a buffer needs (writes per frame) x (frames in flight + 1)
    // versions. If this frame's writes exceed that, the buffer is recreated with more versions, which only affects the
    // draws from now on: the earlier ones keep using the old buffer, through their binding sets.
    const unsigned int framesInFlight = GetMaxFramesInFlight();
    if (framesInFlight > 0)
    {
        if (cb.nWritesFrame != m_nFrameIndex)
        {
            cb.nWritesFrame = m_nFrameIndex;
            cb.nWritesThisFrame = 0;
        }

        const unsigned int requiredVersions = (++cb.nWritesThisFrame) * (framesInFlight + 1);
        if (requiredVersions > cb.nMaxVersions)
        {
            cb.nMaxVersions = Math::Max(requiredVersions, cb.nMaxVersions * 2);
            ShaderProgramNVRHI::CreateConstantBufferObject(cb);
        }
    }

    commandList->writeBuffer(cb.pBuffer, cb.arrData.data(), cb.nSizeBytes);
    cb.bDirty = false;
    cb.nLastWrittenFrame = m_nFrameIndex;
}

void RendererNVRHI::WaitForGPUIdle()
{
    // The upload mutex also serializes the use of the queues (see m_tUploadMutex). D3D queues are thread safe, but
    // Vulkan's vkDeviceWaitIdle() (like vkQueueSubmit()) requires all queues to be externally synchronized.
    const std::lock_guard<std::recursive_mutex> lock(m_tUploadMutex);
    m_pDevice->waitForIdle();
}

void RendererNVRHI::ReleaseDeviceObjects()
{
    // NB: a removed device has no work left to wait for (and NVRHI's D3D11 waitForIdle() asserts on removed devices)
    if (m_pDevice && !IsDeviceLost())
        WaitForGPUIdle();

    if (m_pSamplerStateManager)
        for (unsigned int slot = 0; slot < MAX_NUM_PSAMPLERS; slot++)
            static_cast<SamplerStateNVRHI*>(m_pSamplerStateManager)->m_pSampler[slot] = nullptr;

    m_tBindingSetCache.clear();
    m_tPipelineCache.clear();
    m_tSamplerCache.clear();
    m_tMipGenPipelineCache.clear();

    m_pMipGenSampler = nullptr;
    m_pMipGenBindingLayout = nullptr;
    m_pMipGenPS = nullptr;
    m_pMipGenVS = nullptr;

    m_pZeroVertexBuffer = nullptr;
    for (unsigned int tt = 0; tt < TT_MAX; tt++)
        m_pDummyTexture[tt] = nullptr;

    m_pUploadCommandList = nullptr;
    m_pImmediateGraphicsCommandList = nullptr;

    // The next device's submission IDs start over
    m_nLastFrameSubmissionID = 0;

    RunGarbageCollection();
}

void RendererNVRHI::RunGarbageCollection()
{
    if (!m_pDevice || IsDeviceLost())
        return;

    // Garbage collection retires the command lists that submissions add (see m_tUploadMutex)
    const std::lock_guard<std::recursive_mutex> lock(m_tUploadMutex);

    // The device can still be lost during the call
    try
    {
        m_pDevice->runGarbageCollection();
    }
    catch (const std::exception& e)
    {
        S3D_DBGPRINT("Warning: garbage collection failed (%s), the device is probably lost\n", e.what());
        (void)e;
    }
}

nvrhi::ShaderHandle RendererNVRHI::CompileInternalShader(const char* const source, const char* const entryPoint, const nvrhi::ShaderType type, const char* const debugName)
{
    ShaderCompileDesc compileDesc;
    compileDesc.eFormat = GetShaderBytecodeFormat();
    compileDesc.eStage = type;
    compileDesc.szEntryPoint = entryPoint;
    compileDesc.pSource = source;
    compileDesc.szSourceName = debugName;

    ShaderCompileResult result;
    const bool compiled = ShaderCompilerNVRHI::Compile(compileDesc, result);

    if (!result.szMessages.empty())
        S3D_DBGPRINT("%s\n", result.szMessages.c_str());

    if (!compiled)
    {
        assert(false);
        return nullptr;
    }

    nvrhi::ShaderDesc desc;
    desc.shaderType = type;
    desc.debugName = debugName;
    desc.entryName = entryPoint;

    return m_pDevice->createShader(desc, result.arrBytecode.data(), result.arrBytecode.size());
}

void RendererNVRHI::ExecuteCommands(const std::function<void(nvrhi::ICommandList*)>& recordFn)
{

    // Nothing is recorded on a removed device (e.g. while worker threads are loading resources): NVRHI's uploads copy
    // the data into upload buffers which were mapped before the removal, which can crash (D3D12 RemoveDevice() test).
    // The resources' CPU side copies are uploaded again when the device is recreated (see RecreateGPUResources()).
    if (IsDeviceLost())
        return;

    if (IsRecordingFrame() && IsRenderThread())
    {
        recordFn(m_pImmediateGraphicsCommandList);
        return;
    }

    // Resources can be created/updated from other threads (e.g. while loading)
    const std::lock_guard<std::recursive_mutex> lock(m_tUploadMutex);

    m_pUploadCommandList->open();
    recordFn(m_pUploadCommandList);
    m_pUploadCommandList->close();
    m_pDevice->executeCommandList(m_pUploadCommandList);

    // Release the upload memory of previous submissions (if they completed)
    if (!IsRecordingFrame())
        RunGarbageCollection();
}

const bool RendererNVRHI::SetDisplayResolution(const Vec2i size, const Vec2i offset, const bool fullscreen, const unsigned int refreshRate, const bool vsync)
{
    m_bVSync = vsync;

    // NB: the window offset is not supported, since flip model swap chains always present to the whole window
    m_vBackBufferOffset = fullscreen ? Vec2i(0, 0) : offset;

    // Like D3D9, fullscreen modes are validated against the supported display modes (see DeviceCaps::arrSupportedScreenFormats),
    // while the refresh rate is irrelevant in windowed mode
    Vec2i validSize = size;
    unsigned int validRefreshRate = fullscreen ? refreshRate : 0;
    if (fullscreen)
        ValidateDisplayResolution(validSize, validRefreshRate);

    if (validSize[0] <= 0 || validSize[1] <= 0)
        return false;

    if (validSize == GetBackBufferSize() && fullscreen == m_bFullscreen && validRefreshRate == m_nRefreshRate && !IsFullscreenLost())
        return true;

    assert(GetDeviceState() != DS_RENDERING);
    if (GetDeviceState() == DS_RENDERING)
        return false;

    // Present the pending frame before changing the display mode
    if (GetDeviceState() == DS_PRESENTING)
        SwapBuffers();

    // The requested mode is stored even if it can't be applied right now (e.g. exclusive fullscreen mode can only be
    // entered while the application is in the foreground), so that BeginFrame() can apply it later on
    m_bFullscreen = fullscreen;
    m_nRefreshRate = validRefreshRate;
    if (fullscreen)
        m_vFullscreenSize = validSize;

    return ChangeDisplayMode(validSize, fullscreen, validRefreshRate);
}

const bool RendererNVRHI::ChangeDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate)
{
    // The requested mode is applied once the device has been recreated (the swap chain is created at the window's
    // size, and BeginFrame() restores exclusive fullscreen mode if requested)
    if (IsDeviceLost())
        return false;

    const Vec2i previousSize = GetBackBufferSize();

    const bool success = ApplyDisplayMode(size, fullscreen, refreshRate);

    // The back buffers may have been resized even if entering/leaving fullscreen mode failed
    if (GetBackBufferSize() != previousSize)
        RebindDynamicRenderTargets();

    if (!RenderTarget::GetActiveRenderTarget())
        OnRenderTargetChanged();

    return success;
}

void RendererNVRHI::RebindDynamicRenderTargets()
{
    if (!m_pResourceManager)
        return;

    for (unsigned int i = 0, n = m_pResourceManager->GetTextureCount(); i < n; i++)
    {
        TextureNVRHI* const tex = static_cast<TextureNVRHI*>(m_pResourceManager->GetTexture(i));
        if (tex && tex->IsDynamicRT())
        {
            tex->Unbind();
            tex->Bind();
        }
    }

    // Cached binding sets reference the old textures, which would stay alive until the entries expire (see PurgeCaches())
    m_tBindingSetCache.clear();

    // Framebuffers are recreated on demand (see RenderTargetNVRHI::GetFramebuffer())
}

const Vec2i RendererNVRHI::GetDisplayResolution() const
{
    return GetBackBufferSize();
}

const bool RendererNVRHI::GetVSyncStatus() const
{
    return m_bVSync;
}

const unsigned int RendererNVRHI::GetDisplayRefreshRate() const
{
    return m_nRefreshRate;
}

const PixelFormat RendererNVRHI::GetBackBufferFormat() const
{
    // The swap chain is RGBA8_UNORM (sRGB writes are done through RGBA8_UNORM_SRGB views)
    return PF_A8B8G8R8;
}

const bool RendererNVRHI::IsFullscreen() const
{
    // Requested mode (like D3D9), even if exclusive fullscreen mode is temporarily lost (e.g. after alt-tabbing)
    return m_bFullscreen;
}

void RendererNVRHI::SetViewport(const Vec2i size, const Vec2i offset)
{
    m_tViewport = nvrhi::Viewport(
        (float)offset[0], (float)(offset[0] + size[0]),
        (float)offset[1], (float)(offset[1] + size[1]),
        0.f, 1.f);
}

void RendererNVRHI::OnRenderTargetChanged()
{
    // Like D3D9, setting a render target resets the viewport to the size of the render target
    const Vec2i size = GetActiveRenderTargetSize();
    m_tViewport = nvrhi::Viewport((float)size[0], (float)size[1]);
}

const Vec2i RendererNVRHI::GetActiveRenderTargetSize() const
{
    const RenderTarget* const rt = RenderTarget::GetActiveRenderTarget();
    return rt ? rt->GetSize() : GetBackBufferSize();
}

nvrhi::IFramebuffer* const RendererNVRHI::GetActiveFramebuffer(const bool srgb) const
{
    RenderTarget* const rt = RenderTarget::GetActiveRenderTarget();
    if (rt)
        return static_cast<RenderTargetNVRHI*>(rt)->GetFramebuffer(srgb);
    else
        return GetBackBufferFramebuffer(srgb);
}

void RendererNVRHI::SetActiveShaderProgram(const ShaderProgramType type, ShaderProgramNVRHI* const program)
{
    assert(type > SPT_NONE && type < SPT_MAX);
    m_pActiveProgram[type] = program;
}

ShaderProgramNVRHI* const RendererNVRHI::GetActiveShaderProgram(const ShaderProgramType type) const
{
    assert(type > SPT_NONE && type < SPT_MAX);
    return m_pActiveProgram[type];
}

void RendererNVRHI::SetBoundTexture(const unsigned int slot, const TextureNVRHI* const texture)
{
    assert(slot < MAX_NUM_PSAMPLERS);
    if (slot < MAX_NUM_PSAMPLERS)
        m_pBoundTexture[slot] = texture;
}

const TextureNVRHI* const RendererNVRHI::GetBoundTexture(const unsigned int slot) const
{
    assert(slot < MAX_NUM_PSAMPLERS);
    return slot < MAX_NUM_PSAMPLERS ? m_pBoundTexture[slot] : nullptr;
}

nvrhi::ITexture* const RendererNVRHI::GetDummyTexture(const nvrhi::TextureDimension dim) const
{
    switch (dim)
    {
    case nvrhi::TextureDimension::Texture1D:
        return m_pDummyTexture[TT_1D];
    case nvrhi::TextureDimension::Texture3D:
        return m_pDummyTexture[TT_3D];
    case nvrhi::TextureDimension::TextureCube:
        return m_pDummyTexture[TT_CUBE];
    case nvrhi::TextureDimension::Texture2D:
    default:
        return m_pDummyTexture[TT_2D];
    }
}

nvrhi::ISampler* const RendererNVRHI::GetSampler(const nvrhi::SamplerDesc& desc)
{
    KeyBuilder key;
    key.Add(FloatBits(desc.borderColor.r));
    key.Add(FloatBits(desc.borderColor.g));
    key.Add(FloatBits(desc.borderColor.b));
    key.Add(FloatBits(desc.borderColor.a));
    key.Add(FloatBits(desc.maxAnisotropy));
    key.Add(FloatBits(desc.mipBias));
    key.Add((desc.minFilter ? 1 : 0) | (desc.magFilter ? 2 : 0) | (desc.mipFilter ? 4 : 0));
    key.Add((unsigned long long)desc.addressU | ((unsigned long long)desc.addressV << 8) | ((unsigned long long)desc.addressW << 16));
    key.Add((unsigned long long)desc.reductionType);

    const unsigned long long hash = key.GetHash();

    auto it = m_tSamplerCache.find(hash);
    if (it != m_tSamplerCache.end())
        return it->second;

    nvrhi::SamplerHandle sampler = m_pDevice->createSampler(desc);
    assert(sampler);
    m_tSamplerCache[hash] = sampler;

    return sampler;
}

const bool RendererNVRHI::BeginFrame()
{
    if (GetDeviceState() == DS_RENDERING)
        return true;

    assert(GetDeviceState() == DS_READY);
    if (GetDeviceState() != DS_READY)
        return false;

    // The device was removed (e.g. GPU hang/TDR, driver update or crash). D3D12 devices can't be reset like D3D9 devices,
    // so the device and all GPU objects are recreated. If that fails, frames are skipped and recreation is retried.
    if (IsDeviceLost())
    {
        if (!RecreateDevice())
            return false;
    }

    // Exclusive fullscreen mode was lost (e.g. after alt-tabbing). Like a lost D3D9 device, don't render until it can be
    // restored (i.e. once the application is in the foreground again). As documented in Renderer::BeginFrame(), the client
    // skips the frame and retries later.
    if (m_bFullscreen && IsFullscreenLost())
    {
        if (!CanEnterFullscreen() || !ChangeDisplayMode(m_vFullscreenSize, true, m_nRefreshRate))
            return false;
    }

    // No back buffers to render to (e.g. the swap chain could not be resized)
    if (!GetBackBufferFramebuffer(false))
        return false;

    if (!WaitForBackBuffer())
        return false;

    m_tRenderThreadId = std::this_thread::get_id();
    m_nFrameIndex++;

    // Other threads' uploads have to wait for the end of the frame (see SupportsConcurrentCommandLists())
    if (!SupportsConcurrentCommandLists())
    {
        m_tUploadMutex.lock();
        m_bFrameHoldsUploadMutex = true;
    }

    {
        // Vulkan: opening a command list takes a command buffer from the queue's pool, which garbage collection on other
        // threads refills (see m_tUploadMutex)
        const std::lock_guard<std::recursive_mutex> lock(m_tUploadMutex);
        m_pImmediateGraphicsCommandList->open();
    }

    // The back buffer changes every frame
    if (!RenderTarget::GetActiveRenderTarget())
        OnRenderTargetChanged();

    static_cast<ProfilerNVRHI*>(m_pProfiler)->IssueDisjointQueryBegin();

    return Renderer::BeginFrame();
}

void RendererNVRHI::EndFrame()
{
    assert(GetDeviceState() == DS_RENDERING);
    if (GetDeviceState() != DS_RENDERING)
        return;

    static_cast<ProfilerNVRHI*>(m_pProfiler)->IssueDisjointQueryEnd();

    m_pImmediateGraphicsCommandList->close();

    {
        const std::lock_guard<std::recursive_mutex> lock(m_tUploadMutex);
        OnFrameSubmitting();
        m_nLastFrameSubmissionID = m_pDevice->executeCommandList(m_pImmediateGraphicsCommandList);
    }

    if (m_bFrameHoldsUploadMutex)
    {
        m_bFrameHoldsUploadMutex = false;
        m_tUploadMutex.unlock();
    }

    static_cast<ProfilerNVRHI*>(m_pProfiler)->OnFrameSubmitted();

    Renderer::EndFrame();

    if (m_nFrameIndex % 16 == 0)
        PurgeCaches();
}

void RendererNVRHI::PurgeCaches()
{
    for (auto it = m_tBindingSetCache.begin(); it != m_tBindingSetCache.end();)
    {
        if (it->second.lastUsedFrame + BINDING_SET_CACHE_LIFETIME < m_nFrameIndex)
            it = m_tBindingSetCache.erase(it);
        else
            ++it;
    }
}

void RendererNVRHI::Clear(const Vec4f rgba, const float z, const unsigned int stencil)
{
    assert(IsRecordingFrame());
    if (!IsRecordingFrame())
        return;

    nvrhi::IFramebuffer* const framebuffer = GetActiveFramebuffer(false);
    if (!framebuffer)
        return;

    const nvrhi::FramebufferDesc& desc = framebuffer->getDesc();

    // Targets whose alpha channel is emulated (see IsAlphaEmulated()) are cleared with an alpha of 1
    const unsigned int alphaEmulatedTargets = GetAlphaEmulatedTargetMask();
    for (unsigned int i = 0; i < (unsigned int)desc.colorAttachments.size(); i++)
    {
        const nvrhi::FramebufferAttachment& attachment = desc.colorAttachments[i];
        const float alpha = (alphaEmulatedTargets & (1u << i)) ? 1.f : rgba[3];
        m_pImmediateGraphicsCommandList->clearTextureFloat(attachment.texture, attachment.subresources, nvrhi::Color(rgba[0], rgba[1], rgba[2], alpha));
    }

    if (desc.depthAttachment.valid())
    {
        const nvrhi::FormatInfo& formatInfo = nvrhi::getFormatInfo(desc.depthAttachment.texture->getDesc().format);
        m_pImmediateGraphicsCommandList->clearDepthStencilTexture(
            desc.depthAttachment.texture, desc.depthAttachment.subresources,
            true, z, formatInfo.hasStencil, (uint8_t)stencil);
    }
}

nvrhi::IBindingSet* const RendererNVRHI::GetBindingSet(ShaderProgramNVRHI* const program, nvrhi::IFramebuffer* const framebuffer)
{
    nvrhi::IBindingLayout* const layout = program->GetBindingLayout();
    if (!layout)
        return nullptr;

    SamplerStateNVRHI* const ssm = static_cast<SamplerStateNVRHI*>(m_pSamplerStateManager);
    nvrhi::ICommandList* const commandList = m_pImmediateGraphicsCommandList;

    KeyBuilder key;
    key.AddPtr(layout);

    nvrhi::BindingSetDesc desc;

    // Constant buffers (volatile buffers need to be written at least once in every command list they're used in)
    for (ShaderProgramNVRHI::ConstantBuffer& cb : program->GetConstantBuffers())
    {
        if (cb.bDirty || cb.nLastWrittenFrame != m_nFrameIndex)
            WriteConstantBuffer(commandList, cb);

        desc.bindings.push_back(nvrhi::BindingSetItem::ConstantBuffer(cb.nSlot, cb.pBuffer));
        key.Add(cb.nSlot);
        key.AddPtr(cb.pBuffer);
    }

    // Textures and samplers
    const nvrhi::FramebufferDesc& fbDesc = framebuffer->getDesc();
    for (const ShaderProgramNVRHI::Sampler& smp : program->GetSamplers())
    {
        TextureNVRHI* const tex = const_cast<TextureNVRHI*>(m_pBoundTexture[smp.nSamplerIndex]);
        nvrhi::ITexture* texture = tex ? tex->GetTextureNVRHI() : nullptr;
        nvrhi::Format format = nvrhi::Format::UNKNOWN;
        nvrhi::TextureSubresourceSet subresources = nvrhi::AllSubresources;

        // Sampling from a texture which is also being rendered to is undefined behavior (on D3D9 as well),
        // and it would also cause resource state conflicts, so bind a dummy texture instead.
        if (texture)
        {
            bool isBoundAsRenderTarget = fbDesc.depthAttachment.texture == texture;
            for (const nvrhi::FramebufferAttachment& attachment : fbDesc.colorAttachments)
                isBoundAsRenderTarget = isBoundAsRenderTarget || attachment.texture == texture;

            if (isBoundAsRenderTarget)
            {
                S3D_DBGPRINT("Warning: texture \"%s\" (slot %u) is bound as both a render target and a shader resource\n",
                    texture->getDesc().debugName.c_str(), smp.nSamplerIndex);
                texture = nullptr;
            }
        }

        if (texture)
        {
            if (tex->AreMipsDirty())
                GenerateMips(tex);

            format = tex->GetFormatNVRHI(ssm->GetSRGBEnabled(smp.nSamplerIndex));

            if (ssm->IsMipFilterNone(smp.nSamplerIndex))
                subresources = nvrhi::TextureSubresourceSet(0, 1, 0, nvrhi::TextureSubresourceSet::AllArraySlices);
        }
        else
        {
            texture = GetDummyTexture(smp.eDimension);
        }

        nvrhi::ISampler* const sampler = ssm->GetSamplerNVRHI(smp.nSamplerIndex);
        assert(sampler);

        desc.bindings.push_back(nvrhi::BindingSetItem::Texture_SRV(smp.nTextureSlot, texture, format, subresources));
        desc.bindings.push_back(nvrhi::BindingSetItem::Sampler(smp.nSamplerSlot, sampler));

        key.Add(smp.nTextureSlot);
        key.AddPtr(texture);
        key.Add((unsigned long long)format);
        key.Add((unsigned long long)subresources.baseMipLevel | ((unsigned long long)subresources.numMipLevels << 32));
        key.Add(smp.nSamplerSlot);
        key.AddPtr(sampler);
    }

    const unsigned long long hash = key.GetHash();

    auto it = m_tBindingSetCache.find(hash);
    if (it != m_tBindingSetCache.end() && it->second.key == key.key)
    {
        it->second.lastUsedFrame = m_nFrameIndex;
        return it->second.handle;
    }

    nvrhi::BindingSetHandle bindingSet = m_pDevice->createBindingSet(desc, layout);
    assert(bindingSet);

    CacheEntry<nvrhi::BindingSetHandle>& entry = m_tBindingSetCache[hash];
    entry.key = key.key;
    entry.handle = bindingSet;
    entry.lastUsedFrame = m_nFrameIndex;

    return bindingSet;
}

nvrhi::IGraphicsPipeline* const RendererNVRHI::GetGraphicsPipeline(
    ShaderProgramNVRHI* const vs, ShaderProgramNVRHI* const ps,
    nvrhi::IInputLayout* const inputLayout, const nvrhi::FramebufferInfo& fbInfo)
{
    RenderStateNVRHI* const rsm = static_cast<RenderStateNVRHI*>(m_pRenderStateManager);

    KeyBuilder key;
    key.AddPtr(vs->GetShaderNVRHI());
    key.AddPtr(ps->GetShaderNVRHI());
    key.AddPtr(inputLayout);
    key.AddPtr(vs->GetBindingLayout());
    key.AddPtr(ps->GetBindingLayout());
    key.Add(fbInfo.colorFormats.size());
    for (const nvrhi::Format fmt : fbInfo.colorFormats)
        key.Add((unsigned long long)fmt);
    key.Add((unsigned long long)fbInfo.depthFormat);
    key.Add(fbInfo.sampleCount);
    key.Add(rsm->GetRenderStateHash());
    // Emulated alpha channels have the same formats as real ones (e.g. BGRA8 for X8R8G8B8), see IsAlphaEmulated()
    const unsigned int alphaEmulatedTargets = GetAlphaEmulatedTargetMask();
    key.Add(alphaEmulatedTargets);

    const unsigned long long hash = key.GetHash();

    auto it = m_tPipelineCache.find(hash);
    if (it != m_tPipelineCache.end() && it->second.key == key.key)
    {
        it->second.lastUsedFrame = m_nFrameIndex;
        return it->second.handle;
    }

    nvrhi::GraphicsPipelineDesc desc;
    desc.primType = nvrhi::PrimitiveType::TriangleList;
    desc.inputLayout = inputLayout;
    desc.VS = vs->GetShaderNVRHI();
    desc.PS = ps->GetShaderNVRHI();
    desc.renderState = rsm->GetRenderStateNVRHI();

    // Emulated alpha channels aren't written, so that they keep reading as 1 (see IsAlphaEmulated())
    for (unsigned int i = 0; i < nvrhi::c_MaxRenderTargets; i++)
        if (alphaEmulatedTargets & (1u << i))
            desc.renderState.blendState.targets[i].colorWriteMask = desc.renderState.blendState.targets[i].colorWriteMask & ~nvrhi::ColorMask::Alpha;

    // Without a depth buffer, D3D9 behaves as if depth testing is disabled
    if (fbInfo.depthFormat == nvrhi::Format::UNKNOWN)
    {
        desc.renderState.depthStencilState.depthTestEnable = false;
        desc.renderState.depthStencilState.depthWriteEnable = false;
        desc.renderState.depthStencilState.stencilEnable = false;
    }

    if (vs->GetBindingLayout())
        desc.bindingLayouts.push_back(vs->GetBindingLayout());
    if (ps->GetBindingLayout())
        desc.bindingLayouts.push_back(ps->GetBindingLayout());

    nvrhi::GraphicsPipelineHandle pipeline = m_pDevice->createGraphicsPipeline(desc, fbInfo);
    assert(pipeline);

    CacheEntry<nvrhi::GraphicsPipelineHandle>& entry = m_tPipelineCache[hash];
    entry.key = key.key;
    entry.handle = pipeline;
    entry.lastUsedFrame = m_nFrameIndex;

    return pipeline;
}

void RendererNVRHI::DrawVertexBuffer(VertexBuffer* const vb, const unsigned int vtxOffset, const unsigned int primCount, const unsigned int vtxCount, const unsigned int idxOffset)
{
    assert(IsRecordingFrame());
    if (!IsRecordingFrame() || !vb)
        return;

    // Flushes sampler and render states
    Renderer::DrawVertexBuffer(vb, vtxOffset, primCount, vtxCount, idxOffset);

    ShaderProgramNVRHI* const vs = m_pActiveProgram[SPT_VERTEX];
    ShaderProgramNVRHI* const ps = m_pActiveProgram[SPT_PIXEL];
    assert(vs && ps);
    if (!vs || !ps || !vs->GetShaderNVRHI() || !ps->GetShaderNVRHI())
        return;

    VertexBufferNVRHI* const vertexBuffer = static_cast<VertexBufferNVRHI*>(vb);
    IndexBufferNVRHI* const indexBuffer = static_cast<IndexBufferNVRHI*>(vb->GetIndexBuffer());
    VertexFormatNVRHI* const vertexFormat = static_cast<VertexFormatNVRHI*>(vb->GetVertexFormat());
    assert(vertexBuffer->GetBufferNVRHI() && vertexFormat);
    if (!vertexBuffer->GetBufferNVRHI() || !vertexFormat)
        return;

    nvrhi::IInputLayout* const inputLayout = vertexFormat->GetInputLayout(vs);
    const bool usesDummyVertexBuffer = vertexFormat->UsesDummyVertexBuffer(vs);

    RenderStateNVRHI* const rsm = static_cast<RenderStateNVRHI*>(m_pRenderStateManager);
    nvrhi::IFramebuffer* const framebuffer = GetActiveFramebuffer(rsm->GetSRGBWriteEnabled());
    assert(framebuffer);
    if (!framebuffer)
        return;

    // NB: retrieving the binding sets may generate mips for some of the bound textures, which changes the
    // graphics state, so it needs to be done before setting up the graphics state for this draw call
    nvrhi::IBindingSet* const vsBindingSet = GetBindingSet(vs, framebuffer);
    nvrhi::IBindingSet* const psBindingSet = GetBindingSet(ps, framebuffer);

    nvrhi::GraphicsState state;
    state.pipeline = GetGraphicsPipeline(vs, ps, inputLayout, framebuffer->getFramebufferInfo());
    state.framebuffer = framebuffer;
    state.viewport.addViewport(m_tViewport);
    state.viewport.addScissorRect(rsm->GetScissorRect(m_tViewport));
    state.blendConstantColor = rsm->GetBlendConstantColor();
    state.dynamicStencilRefValue = rsm->GetStencilRef();

    if (vsBindingSet)
        state.addBindingSet(vsBindingSet);
    if (psBindingSet)
        state.addBindingSet(psBindingSet);

    state.addVertexBuffer(nvrhi::VertexBufferBinding().setBuffer(vertexBuffer->GetBufferNVRHI()).setSlot(0).setOffset(0));
    if (usesDummyVertexBuffer)
        state.addVertexBuffer(nvrhi::VertexBufferBinding().setBuffer(m_pZeroVertexBuffer).setSlot(VertexFormatNVRHI::DummyVertexBufferSlot).setOffset(0));

    const bool indexed = indexBuffer && indexBuffer->GetBufferNVRHI();
    if (indexed)
        state.setIndexBuffer(nvrhi::IndexBufferBinding().setBuffer(indexBuffer->GetBufferNVRHI()).setFormat(indexBuffer->GetFormatNVRHI()).setOffset(0));

    m_pImmediateGraphicsCommandList->setGraphicsState(state);

    nvrhi::DrawArguments args;
    args.instanceCount = 1;

    if (indexed)
    {
        args.vertexCount = (primCount ? primCount : indexBuffer->GetElementCount() / 3) * 3;
        args.startIndexLocation = idxOffset;
        args.startVertexLocation = vtxOffset;
        m_pImmediateGraphicsCommandList->drawIndexed(args);
    }
    else
    {
        args.vertexCount = (primCount ? primCount : vb->GetElementCount() / 3) * 3;
        args.startVertexLocation = vtxOffset;
        m_pImmediateGraphicsCommandList->draw(args);
    }
}

void RendererNVRHI::GenerateMips(TextureNVRHI* const texture)
{
    texture->m_bMipsDirty = false;

    nvrhi::ITexture* const tex = texture->GetTextureNVRHI();
    const unsigned int mipCount = texture->GetMipCount();
    if (!tex || mipCount <= 1)
        return;

    assert(texture->GetTextureType() == TT_2D);
    assert(IsRecordingFrame());

    // Mips are generated with the linear (i.e. UNORM) views, like D3D9 does
    const nvrhi::Format format = texture->GetFormatNVRHI(false);

    if (texture->m_arrMipGenFramebuffers.size() != mipCount)
    {
        texture->m_arrMipGenFramebuffers.resize(mipCount);
        texture->m_arrMipGenBindingSets.resize(mipCount);

        for (unsigned int mip = 1; mip < mipCount; mip++)
        {
            nvrhi::FramebufferDesc fbDesc;
            fbDesc.addColorAttachment(nvrhi::FramebufferAttachment().setTexture(tex).setFormat(format).setMipLevel(mip).setArraySlice(0));
            texture->m_arrMipGenFramebuffers[mip] = m_pDevice->createFramebuffer(fbDesc);

            nvrhi::BindingSetDesc bsDesc;
            bsDesc.bindings.push_back(nvrhi::BindingSetItem::Texture_SRV(0, tex, format, nvrhi::TextureSubresourceSet(mip - 1, 1, 0, 1)));
            bsDesc.bindings.push_back(nvrhi::BindingSetItem::Sampler(GetMipGenSamplerSlot(), m_pMipGenSampler));
            texture->m_arrMipGenBindingSets[mip] = m_pDevice->createBindingSet(bsDesc, m_pMipGenBindingLayout);
        }
    }

    nvrhi::IGraphicsPipeline* pipeline = nullptr;
    auto it = m_tMipGenPipelineCache.find((unsigned long long)format);
    if (it != m_tMipGenPipelineCache.end())
    {
        pipeline = it->second;
    }
    else
    {
        nvrhi::GraphicsPipelineDesc desc;
        desc.primType = nvrhi::PrimitiveType::TriangleList;
        desc.VS = m_pMipGenVS;
        desc.PS = m_pMipGenPS;
        desc.renderState.depthStencilState.depthTestEnable = false;
        desc.renderState.depthStencilState.depthWriteEnable = false;
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
        desc.bindingLayouts.push_back(m_pMipGenBindingLayout);

        nvrhi::GraphicsPipelineHandle handle = m_pDevice->createGraphicsPipeline(desc, texture->m_arrMipGenFramebuffers[1]->getFramebufferInfo());
        assert(handle);
        m_tMipGenPipelineCache[(unsigned long long)format] = handle;
        pipeline = handle;
    }

    m_pImmediateGraphicsCommandList->beginMarker("GenerateMips");

    for (unsigned int mip = 1; mip < mipCount; mip++)
    {
        const nvrhi::Viewport viewport((float)texture->GetWidth(mip), (float)texture->GetHeight(mip));

        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = texture->m_arrMipGenFramebuffers[mip];
        state.viewport.addViewportAndScissorRect(viewport);
        state.addBindingSet(texture->m_arrMipGenBindingSets[mip]);
        m_pImmediateGraphicsCommandList->setGraphicsState(state);

        nvrhi::DrawArguments args;
        args.vertexCount = 3;
        m_pImmediateGraphicsCommandList->draw(args);
    }

    m_pImmediateGraphicsCommandList->endMarker();
}

const nvrhi::Format RendererNVRHI::GetTextureFormatNVRHI(const PixelFormat pixelFormat) const
{
    return PixelFormatNVRHI[pixelFormat];
}

const unsigned int RendererNVRHI::GetAlphaEmulatedTargetMask() const
{
    // The back buffer is never emulated (see GetBackBufferFormat())
    const RenderTargetNVRHI* const renderTarget = static_cast<const RenderTargetNVRHI*>(RenderTarget::GetActiveRenderTarget());
    return renderTarget ? renderTarget->GetAlphaEmulatedAttachmentMask() : 0u;
}

void RendererNVRHI::CheckDeviceCaps()
{
    // Feature level 11+ guarantees
    m_tDeviceCaps.bCanAutoGenMipmaps = true; // Emulated, see GenerateMips()
    m_tDeviceCaps.bDynamicTextures = true;
    m_tDeviceCaps.bPresentIntervalImmediate = true;
    m_tDeviceCaps.bPresentIntervalOne = true;
    m_tDeviceCaps.bPresentIntervalTwo = true;
    m_tDeviceCaps.bPresentIntervalThree = true;
    m_tDeviceCaps.bPresentIntervalFour = true;
    m_tDeviceCaps.bMrtIndependentBitDepths = true;
    m_tDeviceCaps.bMrtPostPixelShaderBlending = true;
    m_tDeviceCaps.bAnisotropicFiltering = true;
    m_tDeviceCaps.bDepthBias = true;
    m_tDeviceCaps.bSlopeScaledDepthBias = true;
    m_tDeviceCaps.bMipmapLodBias = true;
    m_tDeviceCaps.bWBuffer = false;
    m_tDeviceCaps.bTextureNPOT = true;
    m_tDeviceCaps.nMaxTextureWidth = 16384;
    m_tDeviceCaps.nMaxTextureHeight = 16384;
    m_tDeviceCaps.nMaxTextureDepth = 2048;
    m_tDeviceCaps.nVertexShaderVersionMajor = 5;
    m_tDeviceCaps.nVertexShaderVersionMinor = 0;
    m_tDeviceCaps.nPixelShaderVersionMajor = 5;
    m_tDeviceCaps.nPixelShaderVersionMinor = 0;
    m_tDeviceCaps.nNumSimultaneousRTs = nvrhi::c_MaxRenderTargets;

    // Supported texture formats
    const unsigned int arrTextureTypeMap[] = {
        FS_TEXTURE1D,   // TT_1D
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
        // There are no 24 bit formats in NVRHI (nor in DXGI). Programmatically created textures will be converted to a
        // supported format by Texture::ValidatePixelFormat(), whereas textures loaded from files are expanded to 32 bit on upload.
        if (pf == PF_R8G8B8)
            continue;

        const nvrhi::Format format = GetTextureFormatNVRHI((PixelFormat)pf);
        const nvrhi::FormatInfo& formatInfo = nvrhi::getFormatInfo(format);
        const bool isDepthStencil = formatInfo.hasDepth || formatInfo.hasStencil;
        const unsigned int support = QueryFormatSupport(format);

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
                    supported = !isDepthStencil && (support & arrTextureTypeMap[tt]) && (support & FS_SHADER_SAMPLE);
                    break;
                case BU_RENDERTAGET:
                    supported = !isDepthStencil && (support & arrTextureTypeMap[tt]) && (support & FS_RENDER_TARGET);
                    break;
                case BU_DEPTHSTENCIL:
                    supported = isDepthStencil && tt == TT_2D && (support & FS_DEPTH_STENCIL) && (support & FS_SHADER_SAMPLE);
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

    S3D_DBGPRINT("Info: %u supported pixel format/usage/texture type combinations\n", (unsigned int)m_tDeviceCaps.arrSupportedPixelFormats.size());
}

void Synesthesia3D::RendererNVRHI::InitializeRenderDoc()
{
#ifdef LOAD_RENDERDOC_DLL
    RENDERDOC_API_1_1_2* rdoc_api = NULL;

#if _DEBUG
    VLDDisable();
#endif

    HINSTANCE hLib = LoadLibraryA("renderdoc.dll");

#if _DEBUG
    VLDEnable();
#endif

    if (HMODULE mod = GetModuleHandleA("renderdoc.dll"))
    {
        pRENDERDOC_GetAPI RENDERDOC_GetAPI =
            (pRENDERDOC_GetAPI)GetProcAddress(mod, "RENDERDOC_GetAPI");
        int ret = RENDERDOC_GetAPI(eRENDERDOC_API_Version_1_1_2, (void**)&rdoc_api);
        assert(ret == 1);
    }
#endif
}

#endif // ENABLE_NVRHI
