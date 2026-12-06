#include "stdafx.h"

#include "Debug.h"

#ifdef WIN32
    #include <Strsafe.h>
#endif

#ifdef _DEBUG
    void _S3D_DBGPRINT(char* szFile, int nLineNumber, char* szDebugFormatString, ...)
    {
    #ifdef WIN32
        #define DBGPRINT_HEADER "%s(%d): [S3D] "
        INT cbFormatString = 0;
        va_list args;
        STRSAFE_LPSTR szDebugString = NULL;
        size_t st_Offset = 0;
    
        va_start(args, szDebugFormatString);
    
        cbFormatString = _scprintf(DBGPRINT_HEADER, szFile, nLineNumber) * sizeof(STRSAFE_LPSTR);
        cbFormatString += _vscprintf(szDebugFormatString, args) * sizeof(STRSAFE_LPSTR) + 2;
    
        /* Depending on the size of the format string, allocate space on the stack or the heap. */
        szDebugString = (STRSAFE_LPSTR)_malloca(cbFormatString);
    
        if (szDebugString)
        {
            /* Populate the buffer with the contents of the format string. */
            StringCbPrintf(szDebugString, cbFormatString, DBGPRINT_HEADER, szFile, nLineNumber);
            HRESULT hr = StringCbLength(szDebugString, cbFormatString, &st_Offset);
            assert(hr == S_OK);
            StringCbVPrintf(&szDebugString[st_Offset], cbFormatString - st_Offset, szDebugFormatString, args);

            OutputDebugString(szDebugString);

            _freea(szDebugString);
        }

        va_end(args);
    #endif
    }
#endif
