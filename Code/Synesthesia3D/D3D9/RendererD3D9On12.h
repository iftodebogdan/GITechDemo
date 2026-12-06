#ifndef RENDERERD3D9ON12_H
#define RENDERERD3D9ON12_H

#include "ResourceData.h"

#if ENABLE_D3D9_ON_12

#include "RendererD3D9.h"

#include <dxgi.h>
#include <d3d9on12.h>

namespace Synesthesia3D
{
    class RendererD3D9On12 : public RendererD3D9
    {
    protected:
        RendererD3D9On12();
        ~RendererD3D9On12();

        IDirect3D9* CreateDriver();
        void ValidateDevice();

    private:
        const bool LoadDLLFunctions();
        IDXGIAdapter1* CreateD3D12Adapter();

        IDirect3D9* WINAPI Direct3DCreate9On12(UINT SDKVersion, D3D9ON12_ARGS* pOverrideList, UINT NumOverrideEntries);

        PFN_Direct3DCreate9On12 m_pfnDirect3DCreate9On12 = nullptr;

        friend class Renderer;
    };
}

#else //ENABLE_D3D9_ON_12

#include "RendererNULL.h"

namespace Synesthesia3D
{
    typedef RendererNULL RendererD3D9On12;
}

#endif //ENABLE_D3D9_ON_12

#endif //RENDERD3D9ON12_H
