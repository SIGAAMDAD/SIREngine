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

#ifndef __SIR_TERRAIN_WORLD_H__
#define __SIR_TERRAIN_WORLD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRTerrainRegion.h"
#include <Core/Math/SIRiVec2.h>
#include <Core/Memory/Pointers/SIRUniquePtr.h>

/*
===============================================================================
Terrain World Architecture

The terrain world consists of uniformly sized, square regions addressed through
a spatial page table. Region dimensions are configurable in the editor but
remain consistent throughout the world.

    World
     +-- Region Page Table
     |    +-- Region
     |         +-- QuadTree
     |         +-- Heightmap
     +-- Shared Geometry
     +-- Physical Heightmap Cache

A region can be addressed directly from a world-space position:

    regionX = floor( worldX / regionSize )
    regionZ = floor( worldZ / regionSize )

Each region contains a quadtree whose root covers the entire region. Every
subsequent depth divides the parent's physical dimensions in half, producing
four equally sized children.

    Patch Size = Region Size / 2^Depth
    Cell Size  = Patch Size / Cells Per Patch Axis

All patches share the same geometry grid, irrespective of their physical
dimensions or quadtree depth. Subdivision increases geometric density by
replacing one patch with four smaller patches containing the same number of
vertices.

The shared vertex buffer contains local X/Z grid coordinates. World-space
positions are reconstructed in the vertex shader using the patch's origin,
cell size and elevation samples from the heightmap.

Terrain LOD is selected using the projected geometric error of each node:

    Screen Error = Geometric Error * Projection Scale / Distance

Nodes exceeding the configured screen-space error threshold are subdivided,
provided their children have sufficient resident heightmap data.

Neighboring rendered patches must differ by no more than one quadtree level,
including across region boundaries. Stitching reconciles their boundary
topology by removing intermediate vertices from the finer patch's indices.

Because stitching only affects index topology, visible patches can be grouped
into sixteen batches corresponding to the possible combinations of stitched
edges. Each batch shares a vertex buffer, index range and rendering pipeline,
while individual instances supply their position, scale and heightmap location.

Terrain streaming operates at two levels:

    Region Residency:
        Availability of regional metadata and resource directories.

    Heightmap Residency:
        Availability of individual elevation tiles in the physical GPU cache.

A region does not require its entire heightmap to be resident. Parent nodes
can represent the terrain until their children's elevation tiles become
available. LOD balancing and stitching are performed against the final
resident patch selection.

The cooker generates the spatial hierarchy, elevation tiles, height bounds,
geometric errors and shared geometry offline. Runtime rendering consists
primarily of traversal, residency management and indexed instanced submission.
===============================================================================
*/
class SIRTerrainWorld
{
public:
	const SIRUniquePtr<SIRTerrainRegion>& GetRegion( const SIRVec3& position ) noexcept;
	const SIRUniquePtr<SIRTerrainRegion>& GetRegion( const SIRiVec2& coordinate ) noexcept;

	void LoadRegion( uint32_t regionId );
	void UnloadRegion( uint32_t regionId );

	float SampleHeight( const SIRVec3& position ) const noexcept;

private:
	SIRTerrainRegionPageTable m_regionPageTable;
	SIRVector<SIRTerrainRegion> m_regions;

	float m_regionPageSize;
};

#endif // __SIR_TERRAIN_WORLD_H__
