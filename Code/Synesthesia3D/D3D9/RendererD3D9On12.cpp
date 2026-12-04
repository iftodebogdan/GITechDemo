/**
 * @file        RendererD3D9On12.cpp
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

#include "RendererD3D9On12.h"
using namespace Synesthesia3D;

#if ENABLE_D3D9_ON_12

#include <dxgi1_4.h>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d12.lib")

RendererD3D9On12::RendererD3D9On12()
    : m_pfnDirect3DCreate9On12(nullptr)
{
    if (!LoadDLLFunctions())
    {
        S3D_DBGPRINT("Failed to load d3d9.dll and/or its functions for D3D9On12.\n");
        assert(false);
    }

    m_eAPI = API_D3D9On12;
}

RendererD3D9On12::~RendererD3D9On12()
{

}

IDXGIAdapter1* RendererD3D9On12::CreateD3D12Adapter()
{
    IDXGIFactory4* dxgiFactory;
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&dxgiFactory));

    if (FAILED(hr))
        return nullptr;

    IDXGIAdapter1* adapter = nullptr;
    IDXGIAdapter1* selectedAdapter = nullptr;

    for (UINT adapterIndex = 0; !selectedAdapter && dxgiFactory->EnumAdapters1(adapterIndex, &adapter) != DXGI_ERROR_NOT_FOUND; adapterIndex++)
    {
        DXGI_ADAPTER_DESC1 desc;
        adapter->GetDesc1(&desc);

        if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
            SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, _uuidof(ID3D12Device), nullptr)))
        {
            S3D_DBGPRINT("Adapter description: %ls\n", desc.Description);
            S3D_DBGPRINT("Adapter LUID: %08x:%08x\n", desc.AdapterLuid.HighPart, desc.AdapterLuid.LowPart);

            // The reference is transferred to the caller
            selectedAdapter = adapter;
        }
        else
        {
            adapter->Release();
        }

        adapter = nullptr;
    }

    dxgiFactory->Release();

    return selectedAdapter;
}

IDirect3D9* RendererD3D9On12::CreateDriver()
{
    IDXGIAdapter1* const adapter = CreateD3D12Adapter();
    if (!adapter)
        return nullptr;

#ifdef _DEBUG
    ID3D12Debug* debugController = nullptr;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
    {
        debugController->EnableDebugLayer();
        debugController->Release();
    }
#endif

    ID3D12Device* d3d12Device = nullptr;
    const HRESULT hr = D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d3d12Device));
    adapter->Release();

    if (FAILED(hr) || !d3d12Device)
    {
        S3D_DBGPRINT("D3D12CreateDevice failed for D3D9On12 (HRESULT %08X)\n", hr);
        return nullptr;
    }

    const LUID adapterLUID = d3d12Device->GetAdapterLuid();

    D3D9ON12_ARGS dArgs;
    ZeroMemory(&dArgs, sizeof(D3D9ON12_ARGS));
    dArgs.Enable9On12 = TRUE;
    dArgs.pD3D12Device = d3d12Device;

    IDirect3D9* const d3d = Direct3DCreate9On12(D3D_SDK_VERSION, &dArgs, 1);

    S3D_DBGPRINT("D3D12 memory address: %p\n", d3d12Device);
    S3D_DBGPRINT("D3D12 device LUID: %08x:%08x\n", adapterLUID.HighPart, adapterLUID.LowPart);
    S3D_DBGPRINT("D3D9 memory address: %p\n", d3d);
    (void)adapterLUID;

    // D3D9On12 holds its own reference to the D3D12 device
    d3d12Device->Release();

    return d3d;
}

void RendererD3D9On12::ValidateDevice()
{
    IDirect3DDevice9On12* d3dtest = nullptr;
    HRESULT hr = GetDevice()->QueryInterface(IID_PPV_ARGS(&d3dtest));

    S3D_DBGPRINT("Query interface returned %08X\n", hr);
    S3D_DBGPRINT("IDirect3DDevice9On12 interface memory address: %p\n", d3dtest);
    (void)hr;

    assert(m_pd3dDevice && d3dtest);

    if (d3dtest)
        d3dtest->Release();
}

const bool RendererD3D9On12::LoadDLLFunctions()
{
    HMODULE hMod = GetModuleHandleA("d3d9.dll");

    if (!hMod)
        hMod = LoadLibraryA("d3d9.dll");

    if (!hMod)
        return false;

    m_pfnDirect3DCreate9On12 = reinterpret_cast<PFN_Direct3DCreate9On12>(GetProcAddress(hMod, "Direct3DCreate9On12"));

    if (!m_pfnDirect3DCreate9On12)
        return false;

    return true;
}

IDirect3D9* WINAPI RendererD3D9On12::Direct3DCreate9On12(UINT SDKVersion, D3D9ON12_ARGS* pOverrideList, UINT NumOverrideEntries)
{
    return m_pfnDirect3DCreate9On12 ? m_pfnDirect3DCreate9On12(SDKVersion, pOverrideList, NumOverrideEntries) : nullptr;
}

#endif //ENABLE_D3D9_ON_12
