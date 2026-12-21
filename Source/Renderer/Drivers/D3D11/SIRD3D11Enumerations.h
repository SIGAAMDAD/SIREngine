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

#ifndef __SIR_D3D11_ENUMERATIONS_H__
#define __SIR_D3D11_ENUMERATIONS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D11Shared.h"

struct SIRD3D11Enumerations
{
	using Usage = D3D11_USAGE;
	using MapType = D3D11_MAP;
	using Comparison = D3D11_COMPARISON_FUNC;
	using Filter = D3D11_FILTER;
	using AddressMode = D3D11_TEXTURE_ADDRESS_MODE;
	using BlendFactor = D3D11_BLEND;
	using BlendOperation = D3D11_BLEND_OP;
	using StencilOperation = D3D11_STENCIL_OP;
	using CullMode = D3D11_CULL_MODE;
	using FillMode = D3D11_FILL_MODE;
	using PrimitiveTopology = D3D11_PRIMITIVE_TOPOLOGY;
};

#endif // __SIR_D3D11_ENUMERATIONS_H__
