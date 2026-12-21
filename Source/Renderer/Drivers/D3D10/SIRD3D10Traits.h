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

#ifndef __SIR_D3D10_TRAITS_H__
#define __SIR_D3D10_TRAITS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D10Shared.h"

class SIRD3D10Traits
{
public:
	using PixelShader = ID3D10PixelShader;
	using VertexShader = ID3D10VertexShader;
	using GeometryShader = ID3D10GeometryShader;
	using Buffer = ID3D10Buffer;
	using RenderTarget = ID3D10RenderTargetView;
	using Resource = ID3D10Resource;
	using DepthStencilView = ID3D10DepthStencilView;
	using ShaderResourceView = ID3D10ShaderResourceView;
	using Texture1D = ID3D10Texture1D;
	using Texture2D = ID3D10Texture2D;
	using Texture3D = ID3D10Texture3D;

	using BufferDesc = D3D10_BUFFER_DESC;
	using Texture1DDesc = D3D10_TEXTURE1D_DESC;
	using Texture2DDesc = D3D10_TEXTURE2D_DESC;
	using Texture3DDesc = D3D10_TEXTURE3D_DESC;
	using ShaderResourceViewDesc = D3D10_SHADER_RESOURCE_VIEW_DESC;

	static constexpr uint32_t ShaderResourceViewBindFlags = D3D10_BIND_SHADER_RESOURCE;
};

#endif // __SIR_D3D10_TRAITS_H__
