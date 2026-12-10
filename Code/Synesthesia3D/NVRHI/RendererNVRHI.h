#ifndef RENDERERNVRHI_H
#define RENDERERNVRHI_H

#include "ResourceData.h"

#if ENABLE_NVRHI

#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>

#include <nvrhi/nvrhi.h>

#include "Renderer.h"
#include "RenderStateNVRHI.h"
#include "ShaderCompilerNVRHI.h"
#include "ShaderProgramNVRHI.h"

namespace Synesthesia3D
{
    class ShaderProgramNVRHI;
    class TextureNVRHI;
    class RenderTargetNVRHI;

    /**
     * @brief   GPU timestamp queries, used by the profiler to measure GPU timings.
     *
     * @details NVRHI's timer queries only provide durations, whereas the profiler (see @ref GPUProfileMarkerResult)
     *          also provides start/end times, so timestamps are implemented natively by each graphics API.
     *
     *          Queries are organized in a ring of frame slots (one per frame that can be in flight), each with a fixed
     *          number of timestamps. Timestamps are written in the frame command list, resolved into CPU readable memory
     *          at the end of the frame, and become available once the GPU has finished the frame.
     */
    class GPUTimestampQueriesNVRHI
    {
    public:
        virtual ~GPUTimestampQueriesNVRHI() {}

        // Number of frame slots and number of timestamps in each frame slot
        virtual const unsigned int GetFrameSlotCount() const PURE_VIRTUAL;
        virtual const unsigned int GetTimestampsPerFrameSlot() const PURE_VIRTUAL;

        // Called at the beginning of each frame which records timestamps, once the frame command list is open
        // (e.g. D3D11 brackets each frame's timestamps with a disjoint query)
        virtual void BeginFrame(nvrhi::ICommandList* const commandList, const unsigned int frameSlot) {}

        // Records a timestamp in the command list
        virtual void WriteTimestamp(nvrhi::ICommandList* const commandList, const unsigned int frameSlot, const unsigned int timestamp) PURE_VIRTUAL;

        // Records the copy of the first timestampCount timestamps of the frame slot into CPU readable memory
        virtual void Resolve(nvrhi::ICommandList* const commandList, const unsigned int frameSlot, const unsigned int timestampCount) PURE_VIRTUAL;

        // Called after the command list containing the frame's timestamps has been submitted
        virtual void SignalFrameSubmitted(const unsigned long long frameIndex) PURE_VIRTUAL;

        // Whether the GPU has finished the given frame (i.e. its resolved timestamps can be read)
        virtual const bool IsFrameComplete(const unsigned long long frameIndex) const PURE_VIRTUAL;

        // Resolved timestamps of a completed frame slot, in ticks (see GetFrequency()). nullptr if they're not reliable
        // (e.g. D3D11's disjoint query reported a change of the timestamp frequency), in which case they're discarded.
        virtual const unsigned long long* const GetTimestamps(const unsigned int frameSlot) PURE_VIRTUAL;

        // Timestamp ticks per second, for the timestamps of a completed frame slot
        virtual const unsigned long long GetFrequency(const unsigned int frameSlot) const PURE_VIRTUAL;
    };

    class RendererNVRHI : public Renderer
    {
    protected:
        RendererNVRHI();
        virtual ~RendererNVRHI();

        virtual void CheckDeviceCaps();

        void InitializeRenderDoc();

    public:
        static RendererNVRHI* const GetInstance();

        virtual void Initialize(void* hWnd) override;

        const bool SetDisplayResolution(
            const Vec2i size,
            const Vec2i offset = Vec2i(0, 0),
            const bool fullscreen = false,
            const unsigned int refreshRate = 0,
            const bool vsync = true) override;
        const Vec2i GetDisplayResolution() const override;
        const bool GetVSyncStatus() const override;
        const unsigned int GetDisplayRefreshRate() const override;
        const PixelFormat GetBackBufferFormat() const override;

        const bool IsFullscreen() const override;
        void SetViewport(const Vec2i size, const Vec2i offset = Vec2i(0, 0)) override;

        const bool BeginFrame() override;
        void EndFrame() override;

        void Clear(const Vec4f rgba, const float z, const unsigned int stencil) override;

        void DrawVertexBuffer(VertexBuffer* const vb, const unsigned int vtxOffset = 0, const unsigned int primCount = 0, const unsigned int vtxCount = 0, const unsigned int idxOffset = 0) override;

        ////////////////////////////////////////////////////////////////////
        // NVRHI backend internals (not part of the public Synesthesia3D API)
        ////////////////////////////////////////////////////////////////////

        nvrhi::IDevice* GetDevice() const { return m_pDevice; }

        // Returns the command list in which the frame is being recorded (only valid between BeginFrame() and EndFrame()).
        nvrhi::ICommandList* GetFrameCommandList() const { return m_pImmediateGraphicsCommandList; }

        // Whether a frame is being recorded (i.e. between BeginFrame() and EndFrame())
        const bool IsRecordingFrame() const { return GetDeviceState() == DS_RENDERING; }

        // Whether the calling thread is the one recording frames
        const bool IsRenderThread() const { return std::this_thread::get_id() == m_tRenderThreadId; }

        // Records some commands (e.g. resource uploads). If a frame is currently being recorded, the commands
        // are recorded in the frame command list, otherwise a dedicated command list is used and submitted immediately.
        void ExecuteCommands(const std::function<void(nvrhi::ICommandList*)>& recordFn);

        // Monotonically increasing counter, incremented at every BeginFrame()
        const unsigned long long GetFrameIndex() const { return m_nFrameIndex; }

        // Draw state tracking
        void SetActiveShaderProgram(const ShaderProgramType type, ShaderProgramNVRHI* const program);
        ShaderProgramNVRHI* const GetActiveShaderProgram(const ShaderProgramType type) const;
        void SetBoundTexture(const unsigned int slot, const TextureNVRHI* const texture);
        const TextureNVRHI* const GetBoundTexture(const unsigned int slot) const;

        // Called when a render target is enabled/disabled (resets the viewport, like D3D9 does)
        void OnRenderTargetChanged();

        // Returns the size of the active render target (or back buffer)
        const Vec2i GetActiveRenderTargetSize() const;

        // Caches
        nvrhi::ISampler* const GetSampler(const nvrhi::SamplerDesc& desc);
        nvrhi::ITexture* const GetDummyTexture(const nvrhi::TextureDimension dim) const;

        // Generates the mip chain of a render target from its first mip
        void GenerateMips(TextureNVRHI* const texture);
        // The sampler's binding slot in the mip generation shader (see MIP_GEN_SHADER_SOURCE): s0 on D3D,
        // binding 1 in SPIR-V (where textures and samplers share the binding numbers)
        const unsigned int GetMipGenSamplerSlot() const { return GetShaderBytecodeFormat() == ShaderBytecodeFormat::SPIRV ? 1 : 0; }

        // The define which identifies the graphics API when compiling shaders (e.g. "NVRHI_D3D12"), see ShaderProgramNVRHI
        virtual const char* const GetShaderTargetDefine() const PURE_VIRTUAL;
        // The shader bytecode format of the graphics API (which also selects the compiler, see ShaderCompilerNVRHI)
        virtual const ShaderBytecodeFormat GetShaderBytecodeFormat() const PURE_VIRTUAL;

        // Compiles HLSL source code (used for internal shaders)
        nvrhi::ShaderHandle CompileInternalShader(const char* const source, const char* const entryPoint, const nvrhi::ShaderType type, const char* const debugName);

        // GPU timestamp queries for the profiler (nullptr if not supported by the graphics API backend)
        virtual GPUTimestampQueriesNVRHI* const GetGPUTimestampQueries() const { return nullptr; }

        // Whether the device was removed (e.g. GPU hang/TDR, driver update or crash), in which case it has to be recreated.
        // Also used to tolerate the errors that a lost device causes (see GetMessageCallback()).
        virtual const bool IsDeviceLost() const { return false; }

        // The NVRHI format of a pixel format's textures (by default, PixelFormatNVRHI). Backends can store formats they
        // don't support in another format, e.g. RendererNVRHIVulkan with NVRHI_VULKAN_EMULATE_X8_FORMATS.
        virtual const nvrhi::Format GetTextureFormatNVRHI(const PixelFormat pixelFormat) const;
        // Whether the pixel format has no alpha channel, but is stored in a format with one (see GetTextureFormatNVRHI()).
        // Its alpha then reads as 1, like on D3D9/DXGI: uploads set it to 1 (TextureNVRHI), render targets are cleared
        // with an alpha of 1 (Clear()), and pipelines don't write it (GetGraphicsPipeline()).
        virtual const bool IsAlphaEmulated(const PixelFormat pixelFormat) const { return false; }

    protected:
        // Receives NVRHI's messages (prints them, and asserts on errors), see nvrhi::IMessageCallback
        static nvrhi::IMessageCallback* const GetMessageCallback();

        // Format support flags (see QueryFormatSupport())
        enum FormatSupport : unsigned int
        {
            FS_TEXTURE1D        = 1 << 0,
            FS_TEXTURE2D        = 1 << 1,
            FS_TEXTURE3D        = 1 << 2,
            FS_TEXTURECUBE      = 1 << 3,
            FS_SHADER_SAMPLE    = 1 << 4,
            FS_RENDER_TARGET    = 1 << 5,
            FS_DEPTH_STENCIL    = 1 << 6
        };

        // FormatSupport flags of a texture format, used to fill the device caps' pixel formats (see CheckDeviceCaps()).
        // For depth-stencil formats: FS_DEPTH_STENCIL if it can be a depth-stencil target, and FS_SHADER_SAMPLE if its
        // depth can be sampled (depth-stencil textures are created typeless, see TextureNVRHI).
        virtual const unsigned int QueryFormatSupport(const nvrhi::Format format) const PURE_VIRTUAL;

        virtual nvrhi::IFramebuffer* const GetBackBufferFramebuffer(const bool srgb) const PURE_VIRTUAL;
        virtual const Vec2i GetBackBufferSize() const PURE_VIRTUAL;

        // Resizes the back buffers and enters/leaves exclusive fullscreen mode (with the given refresh rate, if fullscreen).
        // Called outside of frames. The back buffers must remain valid (at their previous size) if this fails.
        virtual const bool ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate) PURE_VIRTUAL;

        // Whether exclusive fullscreen mode was requested, but the swap chain isn't in fullscreen mode anymore (e.g. because
        // the application lost focus), and whether it can currently be (re)entered (e.g. the application is in the foreground)
        virtual const bool IsFullscreenLost() const { return false; }
        virtual const bool CanEnterFullscreen() const { return true; }

        // Recreates the device, swap chain and all GPU objects (see ReleaseGPUResources() and RecreateGPUResources())
        virtual const bool RecreateDevice() { return false; }

        // Releases/recreates the GPU objects of all resources (including shader programs) and of the renderer itself.
        // Used to recreate the device: the CPU side copies of all resources are kept, so their GPU objects can be recreated.
        void ReleaseGPUResources();
        void RecreateGPUResources();

        // Creates the renderer's own device objects (command lists and internal resources)
        void CreateDeviceObjects();

        // Applies a display mode, and recreates the resources which depend on the back buffer size
        const bool ChangeDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate);

        // Blocks until the GPU is done with the resources of the back buffer about to be rendered to (frame pacing).
        // Returns false if there is no back buffer to render to (e.g. Vulkan: the swap chain could not be recreated), in
        // which case the frame is skipped.
        virtual const bool WaitForBackBuffer() { return true; }

        // Called right before the frame's command list is submitted, with the queues locked (see m_tUploadMutex), so
        // that no other submission comes in between (Vulkan: wait for the acquired swap chain image, signal presentation)
        virtual void OnFrameSubmitting() {}

        // Whether command lists can be recorded concurrently. If not (D3D11: all NVRHI command lists are the same
        // immediate context, which can't be used by several threads, and only one of them can be open at a time),
        // the render thread holds the upload mutex while recording a frame, so other threads' uploads (see
        // ExecuteCommands()) are recorded between frames.
        virtual const bool SupportsConcurrentCommandLists() const { return true; }

        // Releases all NVRHI objects created/cached by the renderer (must be called before destroying the device)
        void ReleaseDeviceObjects();

        // NVRHI's runGarbageCollection() (with the queues locked, see m_tUploadMutex), skipped if the device is lost.
        // NVRHI's Vulkan backend throws vk::DeviceLostError from it on a lost device (it reads the queue's timeline
        // semaphore), which is caught here.
        void RunGarbageCollection();

        // NVRHI's submission ID of the last frame command list (0 if none was submitted on the current device). On Vulkan,
        // the graphics queue's timeline semaphore reaches it when the GPU has finished the frame.
        const unsigned long long GetLastFrameSubmissionID() const { return m_nLastFrameSubmissionID; }

        // Waits until the GPU has finished all submitted command lists (NVRHI's waitForIdle(), with the queues locked)
        void WaitForGPUIdle();

        // Writes a volatile constant buffer's CPU copy to the GPU, in the given command list
        void WriteConstantBuffer(nvrhi::ICommandList* const commandList, ShaderProgramNVRHI::ConstantBuffer& cb);

        // The maximum number of frames the CPU can be ahead of the GPU, if volatile constant buffers have a fixed number
        // of versions which depends on it (Vulkan, see WriteConstantBuffer()). 0 if they don't (D3D11/D3D12).
        virtual const unsigned int GetMaxFramesInFlight() const { return 0; }

        // Removes cache entries that haven't been used in a while
        void PurgeCaches();

        // Recreates the GPU resources of render targets which are sized relative to the back buffer
        void RebindDynamicRenderTargets();

        // Bit i is set if color attachment i of the active framebuffer has an emulated alpha channel (see IsAlphaEmulated())
        const unsigned int GetAlphaEmulatedTargetMask() const;

        void CreateInternalResources();

        nvrhi::IFramebuffer* const GetActiveFramebuffer(const bool srgb) const;

        nvrhi::IBindingSet* const GetBindingSet(ShaderProgramNVRHI* const program, nvrhi::IFramebuffer* const framebuffer);
        nvrhi::IGraphicsPipeline* const GetGraphicsPipeline(
            ShaderProgramNVRHI* const vs, ShaderProgramNVRHI* const ps,
            nvrhi::IInputLayout* const inputLayout, const nvrhi::FramebufferInfo& fbInfo);

        nvrhi::DeviceHandle m_pDevice;
        nvrhi::CommandListHandle m_pImmediateGraphicsCommandList;
        nvrhi::CommandListHandle m_pUploadCommandList;
        // Serializes the upload command list (see ExecuteCommands()) and all submissions to the GPU queues: NVRHI's
        // executeCommandList() and waitForIdle(), and presentation (Vulkan queues must be externally synchronized).
        // Also NVRHI's runGarbageCollection() and the frame command list's open(): NVRHI doesn't synchronize the lists
        // of in-flight command lists that submissions add to and garbage collection retires (D3D12, Vulkan), nor the
        // Vulkan command buffer pool that garbage collection refills and open() takes from.
        std::recursive_mutex m_tUploadMutex;
        bool m_bFrameHoldsUploadMutex = false; // See SupportsConcurrentCommandLists()

        unsigned long long m_nFrameIndex;
        unsigned long long m_nLastFrameSubmissionID = 0; // See GetLastFrameSubmissionID()
        std::thread::id m_tRenderThreadId;

        // Display mode, as requested through SetDisplayResolution() (after validation)
        bool m_bVSync;
        bool m_bFullscreen;
        unsigned int m_nRefreshRate;    // 0 in windowed mode
        Vec2i m_vFullscreenSize;        // Fullscreen display mode size (used to restore fullscreen mode after losing it)

        // Draw state
        ShaderProgramNVRHI* m_pActiveProgram[SPT_MAX];
        const TextureNVRHI* m_pBoundTexture[MAX_NUM_PSAMPLERS];
        nvrhi::Viewport m_tViewport;

        // Internal resources
        nvrhi::TextureHandle m_pDummyTexture[TT_MAX];
        nvrhi::BufferHandle m_pZeroVertexBuffer;

        nvrhi::ShaderHandle m_pMipGenVS;
        nvrhi::ShaderHandle m_pMipGenPS;
        nvrhi::BindingLayoutHandle m_pMipGenBindingLayout;
        nvrhi::SamplerHandle m_pMipGenSampler;
        std::unordered_map<unsigned long long, nvrhi::GraphicsPipelineHandle> m_tMipGenPipelineCache;

        // Caches. Like Donut's (e.g. CommonRenderPasses::PsoCacheKey), each one is keyed by a struct with == and a hash,
        // so lookups are exact: unordered_map compares the keys whose hashes collide. NVRHI provides == and std::hash
        // for BindingSetDesc and FramebufferInfo, but not for SamplerDesc or the raster and depth-stencil states.
        // The raw pointers in the keys stay valid as long as the cached objects exist, since those reference them.
        template<typename T>
        struct CacheEntry
        {
            T                   handle;
            unsigned long long  lastUsedFrame;
        };

        struct BindingSetKey
        {
            nvrhi::BindingSetDesc   desc;
            nvrhi::IBindingLayout*  layout = nullptr;

            bool operator==(const BindingSetKey& other) const { return layout == other.layout && desc == other.desc; }

            struct Hash
            {
                size_t operator()(const BindingSetKey& key) const
                {
                    // Like Donut's BindingCache
                    size_t hash = 0;
                    nvrhi::hash_combine(hash, key.desc);
                    nvrhi::hash_combine(hash, key.layout);
                    return hash;
                }
            };
        };

        struct PipelineKey
        {
            nvrhi::IShader*         vs = nullptr;
            nvrhi::IShader*         ps = nullptr;
            nvrhi::IInputLayout*    inputLayout = nullptr;
            nvrhi::IBindingLayout*  vsBindingLayout = nullptr;
            nvrhi::IBindingLayout*  psBindingLayout = nullptr;
            nvrhi::FramebufferInfo  framebufferInfo;
            RenderStateKey          renderState = {};
            unsigned int            alphaEmulatedTargets = 0; // Emulated alpha channels have the same formats as real ones (see IsAlphaEmulated())

            bool operator==(const PipelineKey& other) const
            {
                return vs == other.vs && ps == other.ps && inputLayout == other.inputLayout
                    && vsBindingLayout == other.vsBindingLayout && psBindingLayout == other.psBindingLayout
                    && framebufferInfo == other.framebufferInfo && renderState == other.renderState
                    && alphaEmulatedTargets == other.alphaEmulatedTargets;
            }

            struct Hash
            {
                size_t operator()(const PipelineKey& key) const
                {
                    size_t hash = 0;
                    nvrhi::hash_combine(hash, key.vs);
                    nvrhi::hash_combine(hash, key.ps);
                    nvrhi::hash_combine(hash, key.inputLayout);
                    nvrhi::hash_combine(hash, key.vsBindingLayout);
                    nvrhi::hash_combine(hash, key.psBindingLayout);
                    nvrhi::hash_combine(hash, key.framebufferInfo);
                    nvrhi::hash_combine(hash, key.renderState);
                    nvrhi::hash_combine(hash, key.alphaEmulatedTargets);
                    return hash;
                }
            };
        };

        struct SamplerKey
        {
            nvrhi::SamplerDesc desc;

            bool operator==(const SamplerKey& other) const
            {
                const nvrhi::SamplerDesc& a = desc;
                const nvrhi::SamplerDesc& b = other.desc;
                return a.borderColor == b.borderColor && a.maxAnisotropy == b.maxAnisotropy && a.mipBias == b.mipBias
                    && a.minFilter == b.minFilter && a.magFilter == b.magFilter && a.mipFilter == b.mipFilter
                    && a.addressU == b.addressU && a.addressV == b.addressV && a.addressW == b.addressW
                    && a.reductionType == b.reductionType;
            }

            struct Hash
            {
                size_t operator()(const SamplerKey& key) const
                {
                    const nvrhi::SamplerDesc& d = key.desc;
                    size_t hash = 0;
                    nvrhi::hash_combine(hash, d.borderColor.r);
                    nvrhi::hash_combine(hash, d.borderColor.g);
                    nvrhi::hash_combine(hash, d.borderColor.b);
                    nvrhi::hash_combine(hash, d.borderColor.a);
                    nvrhi::hash_combine(hash, d.maxAnisotropy);
                    nvrhi::hash_combine(hash, d.mipBias);
                    nvrhi::hash_combine(hash, d.minFilter);
                    nvrhi::hash_combine(hash, d.magFilter);
                    nvrhi::hash_combine(hash, d.mipFilter);
                    nvrhi::hash_combine(hash, d.addressU);
                    nvrhi::hash_combine(hash, d.addressV);
                    nvrhi::hash_combine(hash, d.addressW);
                    nvrhi::hash_combine(hash, d.reductionType);
                    return hash;
                }
            };
        };

        std::unordered_map<SamplerKey, nvrhi::SamplerHandle, SamplerKey::Hash> m_tSamplerCache;
        // Pipelines are kept for the lifetime of the device, like in Donut: unlike binding sets (see PurgeCaches()), they
        // only depend on shaders, formats and states, of which there's a limited number, and they're expensive to create.
        std::unordered_map<PipelineKey, nvrhi::GraphicsPipelineHandle, PipelineKey::Hash> m_tPipelineCache;
        std::unordered_map<BindingSetKey, CacheEntry<nvrhi::BindingSetHandle>, BindingSetKey::Hash> m_tBindingSetCache;

        std::vector<nvrhi::TextureHandle> m_RhiSwapChainBuffers;

        friend class TextureNVRHI;
    };
}

#else // ENABLE_NVRHI

#include "RendererNULL.h"

namespace Synesthesia3D
{
    typedef RendererNULL RendererNVRHI;
}

#endif // ENABLE_NVRHI

#endif // RENDERERNVRHI_H
