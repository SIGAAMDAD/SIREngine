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

#ifndef __SIR_D3D11_DESCRIPTORS_H__
#define __SIR_D3D11_DESCRIPTORS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D11Shared.h"

struct SIRD3D11Descriptors
{
	using Buffer = D3D11_BUFFER_DESC;
	using Texture1D = D3D11_TEXTURE1D_DESC;
	using Texture2D = D3D11_TEXTURE2D_DESC;
	using Texture3D = D3D11_TEXTURE3D_DESC;

	using ShaderResourceView = D3D11_SHADER_RESOURCE_VIEW_DESC;
	using UnorderedAccessView = D3D11_UNORDERED_ACCESS_VIEW_DESC;
	using RenderTargetView = D3D11_RENDER_TARGET_VIEW_DESC;
	using DepthStencilView = D3D11_DEPTH_STENCIL_VIEW_DESC;

	using Sampler = D3D11_SAMPLER_DESC;
	using Rasterizer = D3D11_RASTERIZER_DESC;
	using DepthStencil = D3D11_DEPTH_STENCIL_DESC;
	using Blend = D3D11_BLEND_DESC;

	using InputElement = D3D11_INPUT_ELEMENT_DESC;
	using Query = D3D11_QUERY_DESC;
	using Subresource = D3D11_SUBRESOURCE_DATA;
};

#endif // __SIR_D3D11_DESCRIPTORS_H__
