/**
 * @file        stdafx.h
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
