#ifndef RENDERERNVRHID3D12_H
#define RENDERERNVRHID3D12_H

#include "ResourceData.h"

#if ENABLE_NVRHI_D3D12

#include <memory>

#include <nvrhi/d3d12.h>

#include "RendererNVRHIDXGI.h"

namespace Synesthesia3D
{
    class RendererNVRHID3D12 : public RendererNVRHIDXGI
    {
    protected:
        RendererNVRHID3D12();
        virtual ~RendererNVRHID3D12();

        // RendererNVRHIDXGI hooks
        const bool IsAdapterSupported(IDXGIAdapter1* const adapter) const override;
        const bool CreateDevice() override;
        void DestroyDevice() override;
        IUnknown* const GetSwapChainDevice() const override;
        void OnSwapChainCreated() override;
        void OnSwapChainDestroying() override;
        const UINT GetBackBufferHandleCount() const override;
        const UINT GetCurrentBackBufferHandleIndex() const override;
        nvrhi::TextureHandle CreateBackBufferHandle(const UINT index, const nvrhi::TextureDesc& desc) override;
        void ReleaseNativeBackBuffers() override;
        void DrainGPU() override;
        void OnPresented(const UINT backBufferHandleIndex) override;
        const HRESULT GetDeviceRemovedReason() const override;
        const unsigned int QueryFormatSupportDXGI(const DXGI_FORMAT format) const override;
        const DXGI_FORMAT ConvertFormat(const nvrhi::Format format) const override;

        const bool WaitForBackBuffer() override;

    public:
        void Initialize(void* hWnd) override;

        GPUTimestampQueriesNVRHI* const GetGPUTimestampQueries() const override { return m_pTimestampQueries.get(); }
        const char* const GetShaderTargetDefine() const override { return "NVRHI_D3D12"; }
        const ShaderBytecodeFormat GetShaderBytecodeFormat() const override { return ShaderBytecodeFormat::DXIL; }

    private:
        std::unique_ptr<GPUTimestampQueriesNVRHI> m_pTimestampQueries;

        nvrhi::RefCountPtr<ID3D12Device> m_Device12;
        nvrhi::RefCountPtr<ID3D12CommandQueue> m_GraphicsQueue;
        nvrhi::RefCountPtr<ID3D12CommandQueue> m_ComputeQueue;
        nvrhi::RefCountPtr<ID3D12CommandQueue> m_CopyQueue;

        std::vector<nvrhi::RefCountPtr<ID3D12Resource>> m_SwapChainBuffers;

        // Frame pacing: the frame fence is signalled after each Present(), and each back buffer's event is set
        // once the GPU has finished the last frame which rendered to it (see WaitForBackBuffer())
        nvrhi::RefCountPtr<ID3D12Fence> m_FrameFence;
        std::vector<HANDLE> m_FrameFenceEvents;
        UINT64 m_FrameCount = 1;

        friend class Renderer;
    };
}

#else // ENABLE_NVRHI_D3D12

#include "RendererNULL.h"

namespace Synesthesia3D
{
    typedef RendererNULL RendererNVRHID3D12;
}

#endif // ENABLE_NVRHI_D3D12

#endif // RENDERERNVRHID3D12_H
