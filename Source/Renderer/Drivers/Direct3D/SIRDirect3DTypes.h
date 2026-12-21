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

#ifndef __SIR_DIRECT3D_TYPES_H__
#define __SIR_DIRECT3D_TYPES_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <dxgi.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Renderer/RHI/SIRRenderTypes.h>

struct SIRDirect3DShaderBlob
{
	SIRSpan<const uint8_t> bytes;
	SIRRenderShaderStage eStage{};
	UINT nShaderModel{};
	bool bIsDXIL{};
};

struct SIRDirect3DSwapChainConfig
{
	UINT nWidth{};
	UINT nHeight{};
	UINT nBufferCount{ 3 };
	DXGI_FORMAT eFormat{ DXGI_FORMAT_R8G8B8A8_UNORM };
	UINT nSampleCount{ 1 };

	bool bAllowTearing{};
	bool bHDR{};
	bool bWindowed{ true };
};

#endif // __SIR_DIRECT3D_TYPES_H__
