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

#ifndef __SIR_TERRAIN_REGION_H__
#define __SIR_TERRAIN_REGION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRTerrainTypes.h"
#include "SIRTerrainHeightfield.h"
#include "SIRTerrainQuadTree.h"
#include <Core/Math/SIRVec3.h>
#include <Core/Math/SIRAABB.h>

/*
===============================================================================
Terrain Region

A region is an independently streamable subdivision of the terrain world.
Its physical dimensions are inherited from the world configuration, and its
position is derived from integer region coordinates:

    Region Origin = Region Coordinates * Region Size

Each region owns its quadtree and logical heightmap representation. Geometry
and physical heightmap storage are shared across the terrain world.

Region boundaries are streaming boundaries, not geometric discontinuities.
Neighboring regions must agree on shared elevation samples and participate
in the same LOD balancing and stitching operations.
===============================================================================
*/
class SIRTerrainRegion
{
public:
	const SIRTerrainQuadTree& GetQuadTree() const noexcept;
	const SIRTerrainHeightfield& GetHeightfield() const noexcept;

	const SIRTerrainRegionSettings& GetSettings() const noexcept;
	const SIRAABB& GetBounds() const noexcept;

private:
	SIRTerrainRegionSettings m_settings;

	int32_t m_nRegionX;
	int32_t m_nRegionY;

	SIRTerrainQuadTree m_quadTree;
	SIRTerrainHeightfield m_heightfield;
};

#endif // __SIR_TERRAIN_REGION_H__
