// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//

#ifndef STDAFX_H
#define STDAFX_H

#ifdef WIN32
    // Exclude rarely-used stuff from Windows headers
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <WinBase.h>
#endif

// TODO: reference additional headers your program requires here

// Memory leak guard on debug
#ifdef _DEBUG
    #include <vld.h>
#endif

// Include common header files
#include <assert.h>
#include <malloc.h>

#include <gmtl/gmtl.h>
using namespace gmtl;

#endif //STDAFX_H
