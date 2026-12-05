/**
 * @file        RendererNVRHID3D11.h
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

#ifndef RENDERERNVRHID3D11_H
#define RENDERERNVRHID3D11_H

#include "ResourceData.h"

#if ENABLE_NVRHI_D3D11

#include <memory>

#include <d3d11_1.h>

#include <nvrhi/d3d11.h>

#include "RendererNVRHIDXGI.h"

namespace Synesthesia3D
{
    /**
     * @brief   NVRHI Direct3D 11 backend.
     *
     * @details NVRHI's D3D11 command lists all record into the device's immediate context (commands are executed as
     *          they are recorded), so only one of them can be open at a time and they can't be used concurrently (see
     *          SupportsConcurrentCommandLists()). The immediate context is also made multithread protected, since the
     *          render thread uses it outside of frames (presentation, query results) while other threads upload resources.
     */
    class RendererNVRHID3D11 : public RendererNVRHIDXGI
    {
    protected:
        RendererNVRHID3D11();
        virtual ~RendererNVRHID3D11();

        // RendererNVRHIDXGI hooks
        const bool IsAdapterSupported(IDXGIAdapter1* const adapter) const override;
        const bool CreateDevice() override;
        void DestroyDevice() override;
        IUnknown* const GetSwapChainDevice() const override;
        const UINT GetBackBufferHandleCount() const override;
        const UINT GetCurrentBackBufferHandleIndex() const override;
        nvrhi::TextureHandle CreateBackBufferHandle(const UINT index, const nvrhi::TextureDesc& desc) override;
        void ReleaseNativeBackBuffers() override;
        void DrainGPU() override;
        const HRESULT GetDeviceRemovedReason() const override;
        const unsigned int QueryFormatSupport(const DXGI_FORMAT format) const override;
        const DXGI_FORMAT ConvertFormat(const nvrhi::Format format) const override;

        const bool SupportsConcurrentCommandLists() const override { return false; }

    public:
        void Initialize(void* hWnd) override;

        GPUTimestampQueriesNVRHI* const GetGPUTimestampQueries() const override { return m_pTimestampQueries.get(); }
        const char* const GetShaderTargetDefine() const override { return "NVRHI_D3D11"; }
        const ShaderBytecodeFormat GetShaderBytecodeFormat() const override { return ShaderBytecodeFormat::DXBC; }

    private:
        std::unique_ptr<GPUTimestampQueriesNVRHI> m_pTimestampQueries;

        nvrhi::RefCountPtr<ID3D11Device> m_Device11;
        nvrhi::RefCountPtr<ID3D11DeviceContext> m_ImmediateContext;

        nvrhi::RefCountPtr<ID3D11Texture2D> m_SwapChainBuffer;

        // Frames which can be queued before Present() blocks (frame pacing, see CreateDevice())
        static constexpr UINT MaxFrameLatency = 3;

        friend class Renderer;
    };
}

#else // ENABLE_NVRHI_D3D11

#include "RendererNULL.h"

namespace Synesthesia3D
{
    typedef RendererNULL RendererNVRHID3D11;
}

#endif // ENABLE_NVRHI_D3D11

#endif // RENDERERNVRHID3D11_H
