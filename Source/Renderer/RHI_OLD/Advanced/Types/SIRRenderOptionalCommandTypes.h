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

#ifndef __SIR_RENDER_OPTIONAL_COMMAND_TYPES_H__
#define __SIR_RENDER_OPTIONAL_COMMAND_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderCommandTypes.h"
#include "../../Common/Types/SIRRenderCommonExtensions.h"

// Optional command families: these records are never mandatory fields in common commands.
struct SIRRenderTimestampProperties
{
	double fNanosecondsPerTick;
	uint32_t nValidBits;
	bool bRequiresDisjointQuery;
};

enum class SIRRenderCommandListKind : uint8_t
{
	Primary,
	Secondary
};

enum class SIRRenderCommandState : uint8_t
{
	Idle,
	Recording,
	Closed,
	Pending,
	Invalid
};

struct SIRRenderConstantCommand
{
	SIRRenderByteView bytes;
	uint32_t nShaderStageMask;
	uint32_t nOffsetBytes;
};

struct SIRRenderUserMemoryDraw
{
	SIRRenderByteView vertices;
	SIRRenderByteView indices;
	SIRRenderIndexType eIndexType;
	uint32_t nVertexCount;
	uint32_t nIndexCount;
	uint32_t nFirstVertex;
};

struct SIRRenderQueryRangeDesc

{
	uint32_t nFirstQuery;

	uint32_t nQueryCount;
};

struct SIRRenderQueryCommand
{
	uint32_t nQueryIndex;
	uint32_t nStreamIndex;
};

enum class SIRRenderPredicateMode : uint8_t
{
	Zero,
	NonZero
};

struct SIRRenderDebugMarker
{
	SIRRenderByteView name;
	float szColor[4];
};

// Region clear requires an exact rectangle-preserving backend implementation.
struct SIRRenderPartialClearDesc
{
	SIRRenderAttachmentClearDesc clear;
	SIRRenderRect area;
};
#endif
