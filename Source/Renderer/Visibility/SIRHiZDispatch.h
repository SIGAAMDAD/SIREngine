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

#ifndef __SIR_HI_Z_DISPATCH_H__
#define __SIR_HI_Z_DISPATCH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/Visibility/SIRVisibilityFoundation.h>

// SIRLayout shared with the HLSL SIRHiZParameters constant buffer (b0).
// A pass consumes a single-sample source view and writes one R32F mip view.
struct SIRHiZShaderParameters
{
	uint32_t nSourceWidth;
	uint32_t nSourceHeight;
	uint32_t nDestinationWidth;
	uint32_t nDestinationHeight;
	uint32_t nSourceOriginX;
	uint32_t nSourceOriginY;
	uint32_t nReserved0;
	uint32_t nReserved1;
};
struct SIRHiZDispatch
{
	SIRHiZShaderParameters parameters;
	uint32_t nSourceMip;
	uint32_t nDestinationMip;
	uint32_t nWorkgroupsX;
	uint32_t nWorkgroupsY;
	bool bCopyDepth;
};
struct SIRHiZDepthInput
{
	sirGraphicsTextureDesc_t texture;
	sirGraphicsRect_t viewport;
	SIRVisibilityDepthConvention eConvention;
};
struct SIRHiZDispatchPlan
{
	sirGraphicsTextureDesc_t pyramid;
	uint32_t nPassCount;
	SIRHiZDispatch szPasses[32];
};
// Produces the R32F texture descriptor and deterministic per-mip dispatches.
// Does not create GPU resources or submit commands. A caller must bind each
// source/destination mip separately and synchronize writes before later reads.
// Multisampled depth returns UNSUPPORTED until the device supplies an explicit
// reverse-Z conservative resolve (min across samples) into a single-sample
// view. Invalid input leaves the caller's plan untouched.
SIRGraphicsResult sirHiZPlanDispatches( const SIRHiZLayout& layout, const SIRHiZDepthInput& depth,
                                          SIRHiZDispatchPlan *pPlan ) noexcept;

static_assert( sizeof( SIRHiZShaderParameters ) == 32, "Hi-Z HLSL b0 layout changed" );
static_assert( offsetof( SIRHiZShaderParameters, nSourceOriginX ) == 16, "Hi-Z shader origin offset changed" );

#endif // __SIR_HI_Z_DISPATCH_H__
