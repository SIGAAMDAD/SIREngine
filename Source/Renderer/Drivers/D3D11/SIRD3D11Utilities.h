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

#ifndef __SIR_D3D11_UTILITIES_H__
#define __SIR_D3D11_UTILITIES_H__

#include <Core/SIRPCH.h>
#include <d3d11.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include <Renderer/RHI/SIRRenderTypes.h>

class SIRD3D11Utilities
{
public:
	SIRD3D11Utilities( void ) noexcept = delete;

	static DXGI_FORMAT toDXGIFormat( SIRRenderFormat eFormat ) noexcept;
	static SIRRenderFormat fromDXGIFormat( DXGI_FORMAT format ) noexcept;
	static bool isDepthStencilFormat( SIRRenderFormat eFormat ) noexcept;
	static bool isCompressedFormat( SIRRenderFormat eFormat ) noexcept;
	static bool isTypelessFormat( DXGI_FORMAT format ) noexcept;
	static DXGI_FORMAT getTypelessFormat( DXGI_FORMAT format ) noexcept;
	static DXGI_FORMAT getSRVFormat( DXGI_FORMAT format ) noexcept;
	static DXGI_FORMAT getRTVFormat( DXGI_FORMAT format ) noexcept;
	static DXGI_FORMAT getDSVFormat( DXGI_FORMAT format ) noexcept;
	static DXGI_FORMAT getUAVFormat( DXGI_FORMAT format ) noexcept;

	static D3D11_COMPARISON_FUNC toComparisonFunc( SIRRenderCompareOp eCompareOp ) noexcept;
	static D3D11_BLEND_OP toBlendOp( SIRRenderBlendOp eBlendOp ) noexcept;
	static D3D11_BLEND toBlendFunction( SIRRenderBlendFactor eBlend ) noexcept;
};

#endif // __SIR_D3D11_UTILITIES_H__
