#ifndef RENDERERD3D9_H
#define RENDERERD3D9_H

#ifdef _WINDOWS

#ifdef _DEBUG
    #ifndef D3D_DEBUG_INFO
        #define D3D_DEBUG_INFO
    #endif
#endif

#include <d3d9.h>

#include "Renderer.h"
#include "MappingsD3D9.h"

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
    class ProfilerD3D9;

    class RendererD3D9 : public Renderer
    {
    protected:
        RendererD3D9();
        virtual ~RendererD3D9();

        void        CheckDeviceCaps();
        void        ValidatePresentParameters(D3DPRESENT_PARAMETERS& pp);
        const bool  ResetDevice(D3DPRESENT_PARAMETERS& pp);

        // Used to create the D3DDevice
        IDirect3D9*             m_pD3D;

        // Our rendering device
        IDirect3DDevice9*       m_pd3dDevice;
        D3DPRESENT_PARAMETERS   m_ePresentParameters;

        virtual IDirect3D9*     CreateDriver();
        virtual void            ValidateDevice();

    public:
#if ENABLE_D3D9_ON_12
        static  RendererD3D9* const  GetInstance() { assert(!ms_pInstance || ms_pInstance->GetAPI() == API_D3D9 || ms_pInstance->GetAPI() == API_D3D9On12); return (RendererD3D9*)ms_pInstance; };
#else
        static  RendererD3D9* const  GetInstance() { assert(!ms_pInstance || ms_pInstance->GetAPI() == API_D3D9); return (RendererD3D9*)ms_pInstance; };
#endif

        void        Initialize(void* hWnd);

        const bool          SetDisplayResolution(const Vec2i size, const Vec2i offset = Vec2i(0, 0), const bool fullscreen = false, const unsigned int refreshRate = 0, const bool vsync = true);
        const Vec2i         GetDisplayResolution() const { return Vec2i(m_ePresentParameters.BackBufferWidth, m_ePresentParameters.BackBufferHeight); }
        const bool          GetVSyncStatus() const { return m_ePresentParameters.PresentationInterval != D3DPRESENT_INTERVAL_IMMEDIATE; }
        const unsigned int  GetDisplayRefreshRate() const { return m_ePresentParameters.FullScreen_RefreshRateInHz; }
        const PixelFormat   GetBackBufferFormat() const { return MatchPixelFormat(m_ePresentParameters.BackBufferFormat); }

        void        SetViewport(const Vec2i size, const Vec2i offset = Vec2i(0, 0));
        const bool  IsFullscreen() const { return !m_ePresentParameters.Windowed; }

        const bool  BeginFrame();
        void        EndFrame();
        void        SwapBuffers();
        void        Clear(const Vec4f rgba, const float z, const unsigned int stencil);
        void        DrawVertexBuffer(VertexBuffer* const vb, const unsigned int vtxOffset = 0, const unsigned int primCount = 0, const unsigned int vtxCount = 0, const unsigned int idxOffset = 0);

        IDirect3DDevice9* const GetDevice() const { return m_pd3dDevice; };
        IDirect3D9* const       GetDriver() const { return m_pD3D; }

        ProfilerD3D9* const      GetProfiler() const { return (ProfilerD3D9*)m_pProfiler; }

        friend class Renderer;
    };
}

#else // _WINDOWS

#include "RendererNULL.h"

namespace Synesthesia3D
{
    typedef RendererNULL RendererD3D9;
}

#endif // _WINDOWS

#endif  //RENDERD3D9_H
