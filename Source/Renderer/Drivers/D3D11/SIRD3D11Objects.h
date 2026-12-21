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

#ifndef __SIR_D3D11_OBJECTS_H__
#define __SIR_D3D11_OBJECTS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D11Shared.h"

struct SIRD3D11Objects
{
	using Device = ID3D11Device;
	using Context = ID3D11DeviceContext;
	using Resource = ID3D11Resource;

	using Buffer = ID3D11Buffer;
	using Texture1D = ID3D11Texture1D;
	using Texture2D = ID3D11Texture2D;
	using Texture3D = ID3D11Texture3D;

	using VertexShader = ID3D11VertexShader;
	using PixelShader = ID3D11PixelShader;
	using GeometryShader = ID3D11GeometryShader;
	using HullShader = ID3D11HullShader;
	using DomainShader = ID3D11DomainShader;
	using ComputeShader = ID3D11ComputeShader;

	using ShaderResourceView = ID3D11ShaderResourceView;
	using UnorderedAccessView = ID3D11UnorderedAccessView;
	using RenderTargetView = ID3D11RenderTargetView;
	using DepthStencilView = ID3D11DepthStencilView;

	using SamplerState = ID3D11SamplerState;
	using RasterizerState = ID3D11RasterizerState;
	using DepthStencilState = ID3D11DepthStencilState;
	using BlendState = ID3D11BlendState;

	using InputLayout = ID3D11InputLayout;
	using Query = ID3D11Query;
	using Predicate = ID3D11Predicate;
};

#endif // __SIR_D3D11_OBJECTS_H__
