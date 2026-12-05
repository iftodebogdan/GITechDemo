/**
 * @file        RendererNVRHIDXGI.h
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

#ifndef RENDERERNVRHIDXGI_H
#define RENDERERNVRHIDXGI_H

#include "ResourceData.h"

#if ENABLE_NVRHI_D3D11 || ENABLE_NVRHI_D3D12

#include <vector>

#include <dxgi1_6.h>

#include "RendererNVRHI.h"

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

namespace Synesthesia3D
{
    /**
     * @brief   Common base of the NVRHI backends built on DXGI (D3D11 and D3D12).
     *
     * @details Implements everything which only depends on DXGI: adapter selection, the flip model swap chain and its
     *          back buffer framebuffers, presentation, resizing and exclusive fullscreen mode (on the primary display),
     *          the display mode list, device removal detection and device recreation. The graphics API specific
     *          parts (device creation, frame pacing, GPU synchronization, format support queries) are hooks
     *          implemented by the derived classes.
     */
    class RendererNVRHIDXGI : public RendererNVRHI
    {
    protected:
        RendererNVRHIDXGI();
        // NB: derived classes must call ReleaseDeviceObjects() and DestroyDeviceAndSwapchain() in their destructor,
        // since the API specific hooks can't be called from this class' destructor
        virtual ~RendererNVRHIDXGI();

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

        ////////////////////////////////////////
        // Graphics API specific hooks
        ////////////////////////////////////////

        // Whether a device can be created on this adapter
        virtual const bool IsAdapterSupported(IDXGIAdapter1* const adapter) const PURE_VIRTUAL;

        // Selects the adapter (SelectAdapter(), after enabling any debug layers), creates the native device and the
        // NVRHI device (m_pDevice), and destroys them
        virtual const bool CreateDevice() PURE_VIRTUAL;
        virtual void DestroyDevice() PURE_VIRTUAL;

        // The object the swap chain is created for (D3D12: the graphics queue, D3D11: the device)
        virtual IUnknown* const GetSwapChainDevice() const PURE_VIRTUAL;
        // Additional swap chain creation flags
        virtual const UINT GetAdditionalSwapChainFlags() const { return 0; }
        // Called after the swap chain is created and before it is destroyed (e.g. frame pacing objects)
        virtual void OnSwapChainCreated() {}
        virtual void OnSwapChainDestroying() {}

        // Back buffers which can be accessed by the application (D3D12: all of them, D3D11: only buffer 0, which
        // always is the current back buffer), the one to render to, and the creation of their NVRHI handles
        virtual const UINT GetBackBufferHandleCount() const PURE_VIRTUAL;
        virtual const UINT GetCurrentBackBufferHandleIndex() const PURE_VIRTUAL;
        virtual nvrhi::TextureHandle CreateBackBufferHandle(const UINT index, const nvrhi::TextureDesc& desc) PURE_VIRTUAL;
        // Releases the native back buffer references (after the GPU is idle)
        virtual void ReleaseNativeBackBuffers() {}

        // Waits until the GPU has finished all submitted work, including presentation
        virtual void DrainGPU() PURE_VIRTUAL;

        // Called after presenting the given back buffer
        virtual void OnPresented(const UINT backBufferHandleIndex) {}

        // S_OK if the device hasn't been removed (or doesn't exist)
        virtual const HRESULT GetDeviceRemovedReason() const PURE_VIRTUAL;

        // FormatSupport flags of a format
        virtual const unsigned int QueryFormatSupport(const DXGI_FORMAT format) const PURE_VIRTUAL;

        virtual const DXGI_FORMAT ConvertFormat(const nvrhi::Format format) const PURE_VIRTUAL;

        ////////////////////////////////////////
        // DXGI implementation
        ////////////////////////////////////////

        void CheckDeviceCaps() override;

        const bool CreateSwapChain(void* hWnd);
        const bool CreateRenderTargets();
        void ReleaseRenderTargets();
        void DestroyDeviceAndSwapchain();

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

        // Selects the adapter to create the device on (m_DxgiAdapter)
        void SelectAdapter();

        const bool CreateFactory();

        // The swap chain is created with a UNORM format, and sRGB writes (see RenderState::SetSRGBWriteEnabled())
        // are done through sRGB render target views, which flip model swap chains allow.
        static constexpr nvrhi::Format SwapChainFormat = nvrhi::Format::RGBA8_UNORM;

        HWND m_hWnd = nullptr;
        bool m_bDeviceRecreationPending = false;

        nvrhi::RefCountPtr<IDXGIFactory2> m_DxgiFactory2;
        nvrhi::RefCountPtr<IDXGIAdapter> m_DxgiAdapter;

        DXGI_SWAP_CHAIN_DESC1 m_SwapChainDesc{};
        DXGI_SWAP_CHAIN_FULLSCREEN_DESC m_FullScreenDesc{};
        nvrhi::RefCountPtr<IDXGISwapChain3> m_SwapChain;
        bool m_TearingSupported = false;

        std::vector<nvrhi::FramebufferHandle> m_SwapChainFramebuffers; // [2 * backBufferHandleIndex + srgb]

    public:
        void SwapBuffers() override;
    };
}

#endif // ENABLE_NVRHI_D3D11 || ENABLE_NVRHI_D3D12

#endif // RENDERERNVRHIDXGI_H
