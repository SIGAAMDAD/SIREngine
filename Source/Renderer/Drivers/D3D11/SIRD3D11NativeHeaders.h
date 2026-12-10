/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_D3D11_NATIVE_HEADERS_H__
#define __SIR_D3D11_NATIVE_HEADERS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#if __has_include( <d3d11_1.h>)
#include <d3d11_1.h>
#endif
#if __has_include( <d3d11_2.h>)
#include <d3d11_2.h>
#endif
#if __has_include( <d3d11_3.h>)
#include <d3d11_3.h>
#endif
#if __has_include( <d3d11_4.h>)
#include <d3d11_4.h>
#endif
#include <dxgi.h>
#if __has_include( <dxgi1_2.h>)
#include <dxgi1_2.h>
#endif
#if __has_include( <dxgi1_3.h>)
#include <dxgi1_3.h>
#endif
#if __has_include( <dxgi1_4.h>)
#include <dxgi1_4.h>
#endif
#if __has_include( <dxgi1_5.h>)
#include <dxgi1_5.h>
#endif
#if __has_include( <dxgi1_6.h>)
#include <dxgi1_6.h>
#endif

#endif // __SIR_D3D11_NATIVE_HEADERS_H__
