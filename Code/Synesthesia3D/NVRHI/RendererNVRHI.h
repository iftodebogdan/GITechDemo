/**
 * @file        RendererNVRHI.h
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
#include "ShaderCompilerNVRHI.h"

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

        // The define which identifies the graphics API when compiling shaders (e.g. "NVRHI_D3D12"), see ShaderProgramNVRHI
        virtual const char* const GetShaderTargetDefine() const PURE_VIRTUAL;
        // The shader bytecode format of the graphics API (which also selects the compiler, see ShaderCompilerNVRHI)
        virtual const ShaderBytecodeFormat GetShaderBytecodeFormat() const PURE_VIRTUAL;

        // Compiles HLSL source code (used for internal shaders)
        nvrhi::ShaderHandle CompileInternalShader(const char* const source, const char* const entryPoint, const nvrhi::ShaderType type, const char* const debugName);

        // GPU timestamp queries for the profiler (nullptr if not supported by the graphics API backend)
        virtual GPUTimestampQueriesNVRHI* const GetGPUTimestampQueries() const { return nullptr; }

    protected:
        // Receives NVRHI's messages (prints them, and asserts on errors), see nvrhi::IMessageCallback
        static nvrhi::IMessageCallback* const GetMessageCallback();

        virtual nvrhi::IFramebuffer* const GetBackBufferFramebuffer(const bool srgb) const PURE_VIRTUAL;
        virtual const Vec2i GetBackBufferSize() const PURE_VIRTUAL;

        // Resizes the back buffers and enters/leaves exclusive fullscreen mode (with the given refresh rate, if fullscreen).
        // Called outside of frames. The back buffers must remain valid (at their previous size) if this fails.
        virtual const bool ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate) PURE_VIRTUAL;

        // Whether exclusive fullscreen mode was requested, but the swap chain isn't in fullscreen mode anymore (e.g. because
        // the application lost focus), and whether it can currently be (re)entered (e.g. the application is in the foreground)
        virtual const bool IsFullscreenLost() const { return false; }
        virtual const bool CanEnterFullscreen() const { return true; }

        // Whether the device was removed (e.g. GPU hang/TDR, driver update or crash), in which case it has to be recreated
        virtual const bool IsDeviceLost() const { return false; }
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

        // Blocks until the GPU is done with the resources of the back buffer about to be rendered to (frame pacing)
        virtual void WaitForBackBuffer() {}

        // Whether command lists can be recorded concurrently. If not (D3D11: all NVRHI command lists are the same
        // immediate context, which can't be used by several threads, and only one of them can be open at a time),
        // the render thread holds the upload mutex while recording a frame, so other threads' uploads (see
        // ExecuteCommands()) are recorded between frames.
        virtual const bool SupportsConcurrentCommandLists() const { return true; }

        // Releases all NVRHI objects created/cached by the renderer (must be called before destroying the device)
        void ReleaseDeviceObjects();

        // Removes cache entries that haven't been used in a while
        void PurgeCaches();

        // Recreates the GPU resources of render targets which are sized relative to the back buffer
        void RebindDynamicRenderTargets();

        void CreateInternalResources();

        nvrhi::IFramebuffer* const GetActiveFramebuffer(const bool srgb) const;

        nvrhi::IBindingSet* const GetBindingSet(ShaderProgramNVRHI* const program, nvrhi::IFramebuffer* const framebuffer);
        nvrhi::IGraphicsPipeline* const GetGraphicsPipeline(
            ShaderProgramNVRHI* const vs, ShaderProgramNVRHI* const ps,
            nvrhi::IInputLayout* const inputLayout, const nvrhi::FramebufferInfo& fbInfo);

        nvrhi::DeviceHandle m_pDevice;
        nvrhi::CommandListHandle m_pImmediateGraphicsCommandList;
        nvrhi::CommandListHandle m_pUploadCommandList;
        std::recursive_mutex m_tUploadMutex;
        bool m_bFrameHoldsUploadMutex = false; // See SupportsConcurrentCommandLists()

        unsigned long long m_nFrameIndex;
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

        // Caches
        template<typename T>
        struct CacheEntry
        {
            std::vector<unsigned long long> key;   // Full key, to protect against hash collisions
            T                               handle;
            unsigned long long              lastUsedFrame;
        };

        std::unordered_map<unsigned long long, nvrhi::SamplerHandle> m_tSamplerCache;
        std::unordered_map<unsigned long long, CacheEntry<nvrhi::GraphicsPipelineHandle>> m_tPipelineCache;
        std::unordered_map<unsigned long long, CacheEntry<nvrhi::BindingSetHandle>> m_tBindingSetCache;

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
