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

#ifndef __SIR_RENDER_COMMAND_TYPES_H__
#define __SIR_RENDER_COMMAND_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../../Common/Types/SIRRenderOperations.h"
#include "../../Common/Types/SIRRenderCommonExtensions.h"
#include <Core/Containers/Sequences/SIRArray.h>

// Operation identifiers are discovery vocabulary, not mandatory virtual methods.
enum class SIRRenderCommandAvailability : uint8_t
{
	Unsupported,
	Native,
	EmulatedGPU,
	EmulatedCPU
};

struct SIRRenderCommandSupport
{
	SIRRenderFeatureSet requiredFeatures;
	uint32_t nMaxBatchCount;
	SIRRenderCommandAvailability eAvailability;
};

using SIRRenderCommandProfile = SIRArray<SIRRenderCommandSupport, SIRRenderCommandOp::Count>;

struct SIRRenderVertexBufferBind
{
	uint64_t nOffsetBytes;
	uint32_t nSlot;
};

struct SIRRenderIndexBufferBind
{
	uint64_t nOffsetBytes;
	SIRRenderIndexType eIndexType;
};

// Full active attachment clear. Partial clears use the optional region-aware operation.
// Clear ignores the bound raster write masks; save/restore legacy state where necessary.
struct SIRRenderAttachmentClearDesc
{
	SIRRenderColorValue color;
	float fDepth;
	uint32_t nStencil;
	SIRRenderTextureAspect eAspects;
	uint32_t nColorAttachment{}; // Color output index; ignored for depth/stencil-only clear.
};
#endif
