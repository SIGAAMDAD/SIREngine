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

#ifndef __SIR_TERRAIN_COOKER_H__
#define __SIR_TERRAIN_COOKER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRTerrainTypes.h"
#include "SIRTerrainWorld.h"
#include "SIRTerrainRegion.h"
#include <Core/Containers/Sequences/SIRArray.h>

static constexpr const uint64_t TERRAIN_HEADER_MAGIC = 0x0;

struct SIRTerrainDataHeader
{
	uint64_t nMagic;
};

struct SIRTerrainGeometryHeader
{
	uint32_t nMagic;
	uint32_t nVersion;

	uint32_t nCellsPerPatch;
	uint32_t nVertexCount;
	uint32_t nIndexCount;

	SIRArray<SIRTerrainIndexRange, TERRAIN_STITCH_VARIANT_COUNT> szStitchRanges;
};

/*
===============================================================================
Terrain Cooker

Converts editor-authored terrain into binary resources suitable for runtime
streaming and rendering.

The requested region size, finest patch size, cell size, maximum LOD and
heightmap resolution are resolved into a compatible configuration before
cooking begins.

Quadtree subdivisions require successive patch dimensions to decrease by a
factor of two. The geometry grid must contain an even number of cells per
axis for the boundary stitching algorithm.

Regional Cooking
----------------

    1. Resolve terrain dimensions.
    2. Construct the regional quadtree.
    3. Generate elevation tiles for every node.
    4. Calculate conservative leaf height bounds.
    5. Propagate height bounds through parent nodes.
    6. Calculate geometric approximation errors.
    7. Encode independently streamable elevation tiles.
    8. Serialize regional metadata and resource directories.

Geometric error is the maximum deviation between the source terrain surface
and the triangular approximation reconstructed from a node's geometry grid:

    Error = max( abs( Source Height - Reconstructed Height ) )

Shared Geometry Cooking
-----------------------

    1. Generate integer grid coordinates.
    2. Generate all sixteen stitching topologies.
    3. Optionally optimize each topology for vertex cache locality.
    4. Record index ranges and serialize shared geometry.

Shared geometry is generated once per unique grid configuration rather than
once per region.

The cooker constructs every available terrain representation offline.
The runtime selects which representations to render according to visibility,
projected geometric error and resource residency.
===============================================================================
*/
class SIRTerrainCooker
{
public:
	bool bakeWorld( const SIRTerrainWorld& rWorld ) noexcept;
	bool bakeRegion( const SIRTerrainRegion& rRegion ) noexcept;
	bool bakeGeoemetry( uint32_t nCells ) noexcept;

private:
	void bakeQuadTree( const SIRTerrainRegion& rRegion ) noexcept;
	void bakeHeightfield( const SIRTerrainRegion& rRegion ) noexcept;
};

#endif // __SIR_TERRAIN_COOKER_H__
