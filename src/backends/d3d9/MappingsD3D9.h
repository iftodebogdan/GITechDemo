#ifndef MAPPINGSD3D9_H
#define MAPPINGSD3D9_H

#include <d3d9.h>

#include <Synesthesia3D/ResourceData.h>

namespace Synesthesia3D
{
    //These are used to translate platform independent flags to D3D9 format
    extern const DWORD BufferUsageD3D9[BU_MAX];
    extern const DWORD BufferLockingD3D9[BL_MAX];
    extern const BYTE VertexAttributeTypeD3D9[VAT_MAX];
    extern const BYTE VertexAttributeSemanticD3D9[VAS_MAX];
    extern const D3DFORMAT IndexBufferFormatD3D9[IBF_MAX];
    extern const D3DFORMAT PixelFormatD3D9[PF_MAX];
    extern const DWORD RenderStateMappingD3D9[RS_MAX];
    extern const DWORD TextureAddressingModeD3D9[SAM_MAX];
    extern const DWORD MinMagFilterD3D9[SF_MAX];
    extern const DWORD MipFilterD3D9[SF_MAX];
    extern const D3DRESOURCETYPE TextureTypeD3D9[TT_MAX];
    extern const unsigned int CubeFaceIndexD3D9[FACE_MAX];

    const SamplerFilter         MatchFilterType(const DWORD min, const DWORD mag, const DWORD mip);
    const SamplerAddressingMode MatchAddressingMode(const DWORD sam);
    const PixelFormat           MatchPixelFormat(const D3DFORMAT fmt);
}

#endif //MAPPINGD3D9_H
