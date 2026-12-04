/**
 * @file        RendererNVRHID3D12.h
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

#ifndef RENDERERNVRHID3D12_H
#define RENDERERNVRHID3D12_H

#include "ResourceData.h"

#if ENABLE_NVRHI_D3D12

#include <memory>

#include <dxgi1_6.h>

#include <nvrhi/d3d12.h>

#include "RendererNVRHI.h"

namespace Synesthesia3D
{
    class RendererNVRHID3D12 : public RendererNVRHI
    {
    protected:
        RendererNVRHID3D12();
        virtual ~RendererNVRHID3D12();

        void CreateDevice();
        const bool CreateSwapChain(void* hWnd);
        const bool CreateRenderTargets();
        void DestroyDeviceAndSwapchain();
        void ReleaseRenderTargets();

        void CheckDeviceCaps() override;

        nvrhi::IFramebuffer* const GetBackBufferFramebuffer(const bool srgb) const override;
        const Vec2i GetBackBufferSize() const override;
        const bool ApplyDisplayMode(const Vec2i size, const bool fullscreen, const unsigned int refreshRate) override;
        const bool IsDeviceLost() const override;
        const bool RecreateDevice() override;
        const bool IsFullscreenLost() const override;
        const bool CanEnterFullscreen() const override;

        // Whether the swap chain is currently in exclusive fullscreen mode
        const bool IsSwapChainFullscreen() const;

        // The output (monitor) used for exclusive fullscreen mode (nullptr if not found)
        nvrhi::RefCountPtr<IDXGIOutput> GetPrimaryOutput() const;
        void WaitForBackBuffer() override;

    public:
        void Initialize(void* hWnd) override;

        void SwapBuffers() override;

        GPUTimestampQueriesNVRHI* const GetGPUTimestampQueries() const override { return m_pTimestampQueries.get(); }

    private:
        void SelectAdapter();

        HWND m_hWnd = nullptr;
        bool m_bDeviceRecreationPending = false;

        std::unique_ptr<GPUTimestampQueriesNVRHI> m_pTimestampQueries;

        std::vector<nvrhi::FramebufferHandle> m_SwapChainFramebuffers; // [2 * bufferIndex + srgb]
        nvrhi::RefCountPtr<IDXGIFactory2> m_DxgiFactory2;
        nvrhi::RefCountPtr<IDXGIAdapter> m_DxgiAdapter;
        nvrhi::RefCountPtr<ID3D12Device> m_Device12;
        nvrhi::RefCountPtr<ID3D12CommandQueue> m_GraphicsQueue;
        nvrhi::RefCountPtr<ID3D12CommandQueue> m_ComputeQueue;
        nvrhi::RefCountPtr<ID3D12CommandQueue> m_CopyQueue;

        DXGI_SWAP_CHAIN_DESC1 m_SwapChainDesc{};
        DXGI_SWAP_CHAIN_FULLSCREEN_DESC m_FullScreenDesc{};
        nvrhi::RefCountPtr<IDXGISwapChain3> m_SwapChain;

        std::vector<nvrhi::RefCountPtr<ID3D12Resource>> m_SwapChainBuffers;
        nvrhi::RefCountPtr<ID3D12Fence> m_FrameFence;
        std::vector<HANDLE> m_FrameFenceEvents;

        bool m_TearingSupported = false;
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

#endif // ENABLE_NVRHI_D3D11

#endif // RENDERERNVRHID3D11_H
