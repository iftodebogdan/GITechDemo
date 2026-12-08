#include "stdafx.h"

#include "RendererD3D9On12.h"
using namespace Synesthesia3D;

#if ENABLE_D3D9_ON_12

// Known issue: in windowed mode, the window stays blank (white). Fullscreen mode works.
//
// Findings (RTX 3090, NVIDIA driver 621.47, Windows 11; console and Remote Desktop alike):
// - GITechDemo renders correctly: a back buffer readback (GetRenderTargetData()) right before Present() had the same
//   kind of content as on native D3D9, and Present() returned S_OK. Presenting without the destination rectangle made
//   no difference.
// - A minimal standalone program (windowed, clear to red, Present()) reproduces it, so it's the system's D3D9On12
//   layer (part of Windows), not this code. Windowed swap effects tested:
//     D3DSWAPEFFECT_DISCARD (used here), COPY, FLIP: native D3D9 shows red, D3D9On12 stays blank, whether D3D9On12
//       gets our D3D12 device or creates its own;
//     D3DSWAPEFFECT_FLIPEX (D3D9Ex: Direct3DCreate9On12Ex(), CreateDeviceEx(), PresentEx()): works on both.
// - The D3D12 debug layer reports two "ID3D12CompatibilityDevice::ReflectSharedProperties: Resource provided was
//   not shared by D3D11" errors from D3D9On12's shared surface code at startup.
//
// Suggested fix (not done, D3D9On12 is only used for PIX captures of the D3D9 path):
// 1. Create the D3D9Ex interfaces: Direct3DCreate9On12Ex() and CreateDeviceEx(), with D3DSWAPEFFECT_FLIPEX in
//    windowed mode (BackBufferCount >= 2).
// 2. D3D9Ex doesn't support D3DPOOL_MANAGED, which TextureD3D9 uses: create the textures in D3DPOOL_DEFAULT and
//    upload them through D3DPOOL_SYSTEMMEM staging textures (UpdateTexture()), at least on the D3D9Ex path.
// 3. FLIPEX is windowed only: switch to D3DSWAPEFFECT_DISCARD for exclusive fullscreen mode (ResetEx()), and back.
// 4. Flip model swap chains present to the whole window, so the back buffer offset (Present()'s destination
//    rectangle) can't be supported in windowed mode.
// 5. D3D9Ex devices report device loss differently (no D3DERR_DEVICELOST for focus loss; CheckDeviceState()), so the
//    device lost/reset handling of RendererD3D9 needs to be checked for this path.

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
