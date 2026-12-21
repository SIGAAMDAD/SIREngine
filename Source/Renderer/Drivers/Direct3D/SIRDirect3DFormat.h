/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_DIRECT3D_FORMAT_H__
#define __SIR_DIRECT3D_FORMAT_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <d3d9.h>
#include <dxgi.h>

struct SIRDirectXFormatEntry
{
	DXGI_FORMAT dxgi{};
	D3DFORMAT d3d9{};
	UINT nBytesPerPixel{};
	UINT nBlockSize{};

	bool bIsSRBG : 1 = false;
	bool bIsDepth : 1 = false;
	bool bIsCompressed : 1 = false;
};

#endif // __SIR_DIRECT3D_FORMAT_H__
