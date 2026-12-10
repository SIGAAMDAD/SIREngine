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

#ifndef __SIR_TERRAIN_TYPES_H__
#define __SIR_TERRAIN_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

//=============================================================
// assuming meter sizes
static constexpr const size_t MAX_TERRAIN_REGION_WIDTH = 1024;
static constexpr const size_t MAX_TERRAIN_REGION_HEIGHT = 1024;

static constexpr const uint32_t TERRAIN_STITCH_EDGE_COUNT = 16;
static constexpr const uint32_t TERRAIN_STITCH_VARIANT_COUNT = 1U << TERRAIN_STITCH_EDGE_COUNT;

enum class SIRTerrainStichFlags : uint8_t
{
	None = 0,
	North = 1U << 0U,
	East = 1U << 1U,
	South = 1U << 2U,
	West = 1U << 3U
};

struct SIRTerrainQuadTreeNode
{
	static constexpr uint32_t InvalidChild = UINT32_MAX;

	uint32_t m_firstChild = InvalidChild;

	uint16_t m_x = 0;
	uint16_t m_z = 0;
	uint8_t m_depth = 0;

	float m_minHeight = 0.0f;
	float m_maxHeight = 0.0f;

	bool IsLeaf() const noexcept
	{
		return m_firstChild == InvalidChild;
	}
};

// Global SIRTerrainWorld region settings
struct SIRTerrainRegionSettings
{
	float fRegionSize;
	float fPatchSize;
	float fCellSize;

	uint32_t nHeightSamplesPerCell;
	uint32_t nMaxLOD;
};

struct SIRTerrainIndexRange
{
	uint16_t nFirstIndex;
	uint16_t nIndexCount;
};

#endif // __SIR_TERRAIN_TYPES_H__
